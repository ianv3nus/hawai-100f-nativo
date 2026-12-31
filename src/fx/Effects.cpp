#include "Effects.h"
#include <BinaryData.h>

namespace fx {
namespace {
void removeSource(std::vector<Source>& list, int from) {
    list.erase(std::remove_if(list.begin(), list.end(), [from] (const Source& s) { return s.node == from; }), list.end());
}
}

Effects::Effects() {
    startMs = juce::Time::getMillisecondCounterHiRes();
    prepare(48000);
    startTimer(10);
}

Effects::~Effects() { stopTimer(); }

void Effects::prepare(double sampleRate) {
    const juce::ScopedLock sl(scriptLock);
    if (sampleRate == sr) return;
    const auto saved = state;
    sr = sampleRate;
    impulses.clear();
    auto fresh = std::make_unique<Graph>();
    staged.clear();
    commands.clear();
    nextId = 3;
    for (int id : { Graph::INPUT, Graph::OUTPUT }) {
        auto n = std::make_unique<GainNode>();
        n->sr = sr;
        staged[id] = n.get();
        fresh->nodes[id] = std::move(n);
    }
    {
        const juce::ScopedLock al(audioLock);
        graph = std::move(fresh);
        fill = 0;
        std::fill(outL, outL + BLOCK, 0.0f);
        std::fill(outR, outR + BLOCK, 0.0f);
    }
    engine = std::make_unique<juce::JavascriptEngine>();
    engine->maximumExecutionTime = juce::RelativeTime::seconds(30);
    registerNative();
    run(juce::String::fromUTF8(BinaryData::dsp_js, BinaryData::dsp_jsSize));
    run("hawai.init(" + juce::String(sr) + ")");
    topologyChanged = true;
    commit();
    defs = juce::JSON::parse(engine->evaluate("hawai.defs()").toString());
    if (saved.isNotEmpty()) call("setState", { saved });
    else state = engine->evaluate("hawai.getState()").toString();
}

void Effects::run(const juce::String& code) {
    const auto result = engine->execute(code);
    if (result.failed()) lastError = result.getErrorMessage();
}

void Effects::call(const juce::String& function, const std::vector<juce::var>& args) {
    const juce::ScopedLock sl(scriptLock);
    juce::StringArray literals;
    for (auto& a : args) literals.add(juce::JSON::toString(a, true));
    run("hawai." + function + "(" + literals.joinIntoString(",") + ")");
    commit();
    state = engine->evaluate("hawai.getState()").toString();
}

juce::String Effects::getState() {
    const juce::ScopedLock sl(scriptLock);
    return state;
}

void Effects::tick(double ms) {
    const juce::ScopedTryLock sl(scriptLock);
    if (! sl.isLocked() || engine == nullptr) return;
    if ((bool) engine->evaluate("hawai.tick(" + juce::String(ms) + ")")) commit();
}

// Applies everything the script asked for in one go, between two audio blocks.
void Effects::commit() {
    if (commands.empty() && ! topologyChanged) return;
    {
        const juce::ScopedLock al(audioLock);
        for (auto& c : commands) c();
        commands.clear();
        if (topologyChanged) graph->compile();
        topologyChanged = false;
    }
    trash.clear();
}

void Effects::process(const float* mono, float* left, float* right, int numSamples) {
    const juce::ScopedLock al(audioLock);
    if (numSamples % BLOCK != 0) buffered = true;
    if (! buffered) {
        for (int i = 0; i < numSamples; i += BLOCK) graph->render(mono + i, left + i, right + i);
        return;
    }
    for (int i = 0; i < numSamples; ++i) {
        inFifo[fill] = mono[i];
        left[i] = outL[fill];
        right[i] = outR[fill];
        if (++fill == BLOCK) {
            graph->render(inFifo, outL, outR);
            fill = 0;
        }
    }
}

void Effects::registerNative() {
    using Args = const juce::var::NativeFunctionArgs&;
    auto* n = new juce::DynamicObject();

    n->setMethod("create", [this] (Args a) -> juce::var {
        const auto type = a.arguments[0].toString();
        std::unique_ptr<Node> node;
        if (type == "gain") node = std::make_unique<GainNode>();
        else if (type == "biquad") node = std::make_unique<BiquadNode>();
        else if (type == "delay") node = std::make_unique<DelayNode>((double) a.arguments[1]);
        else if (type == "shaper") node = std::make_unique<ShaperNode>();
        else if (type == "osc") node = std::make_unique<OscNode>();
        else if (type == "splitter") node = std::make_unique<SplitterNode>();
        else if (type == "merger") node = std::make_unique<MergerNode>();
        else if (type == "convolver") node = std::make_unique<ConvolverNode>();
        else if (type == "compressor") node = std::make_unique<CompressorNode>();
        else if (type == "phaser") { auto p = std::make_unique<PhaserNode>(); p->fx.prepare(sr); node = std::move(p); }
        else if (type == "flanger") { auto p = std::make_unique<FlangerNode>(); p->fx.prepare(sr); node = std::move(p); }
        else { auto p = std::make_unique<Ps3Node>(); p->ps3.prepare(sr); node = std::move(p); }
        node->sr = sr;
        const int id = nextId++;
        staged[id] = node.get();
        // The graph takes ownership at commit time.
        auto holder = std::make_shared<std::unique_ptr<Node>>(std::move(node));
        queue([this, id, holder] { graph->nodes[id] = std::move(*holder); });
        return id;
    });

    // Removes a discarded node. It is freed after the audio lock is released (see commit).
    n->setMethod("destroy", [this] (Args a) -> juce::var {
        const int id = a.arguments[0];
        if (staged.erase(id) == 0) return {};
        queue([this, id] {
            for (auto& [other, node] : graph->nodes) {
                for (auto& port : node->inputs) removeSource(port, id);
                for (auto& [pn, p] : node->params) removeSource(p.inputs, id);
            }
            auto found = graph->nodes.find(id);
            if (found != graph->nodes.end()) { trash.push_back(std::move(found->second)); graph->nodes.erase(found); }
        });
        topologyChanged = true;
        return {};
    });

    n->setMethod("mod", [this] (Args a) -> juce::var {
        Node* dest = &node(a.arguments[0]);
        std::vector<double> v;
        for (int i = 1; i < a.numArguments; ++i) v.push_back(a.arguments[i]);
        queue([dest, v] {
            if (dest->type == Type::Phaser && v.size() == Phaser::N) static_cast<PhaserNode*>(dest)->fx.setParams(v.data());
            if (dest->type == Type::Flanger && v.size() == Flanger::N) static_cast<FlangerNode*>(dest)->fx.setParams(v.data());
        });
        return {};
    });

    n->setMethod("connect", [this] (Args a) -> juce::var {
        const int from = a.arguments[0], out = a.arguments[1], to = a.arguments[2], in = a.arguments[3];
        Node* dest = &node(to);
        queue([=] {
            auto& list = dest->inputs.at((size_t) in);
            for (auto& s : list) if (s.node == from && s.out == out) return;
            list.push_back({ from, out });
        });
        topologyChanged = true;
        return {};
    });

    n->setMethod("connectParam", [this] (Args a) -> juce::var {
        const int from = a.arguments[0], out = a.arguments[1], to = a.arguments[2];
        const auto name = a.arguments[3].toString().toStdString();
        Node* dest = &node(to);
        queue([=] { dest->params.at(name).inputs.push_back({ from, out }); });
        topologyChanged = true;
        return {};
    });

    // to == 0 removes every outgoing connection; a name limits it to that parameter.
    n->setMethod("disconnect", [this] (Args a) -> juce::var {
        const int from = a.arguments[0], to = a.arguments[1];
        const auto name = a.arguments[2].toString().toStdString();
        queue([this, from, to, name] {
            for (auto& [id, node] : graph->nodes) {
                if (to != 0 && id != to) continue;
                if (name.empty()) for (auto& port : node->inputs) removeSource(port, from);
                for (auto& [pn, p] : node->params) if (to == 0 || pn == name) removeSource(p.inputs, from);
            }
        });
        topologyChanged = true;
        return {};
    });

    n->setMethod("param", [this] (Args a) -> juce::var {
        Node* dest = &node(a.arguments[0]);
        const auto name = a.arguments[1].toString().toStdString();
        const int op = a.arguments[2];
        const double value = a.arguments[3], tc = a.arguments[4], rate = sr;
        queue([=] {
            auto& p = dest->params.at(name);
            if (op == 0) p.value = p.target = value;
            else if (op == 1) { p.target = value; p.coeff = tc > 0 ? 1 - std::exp(-1 / (tc * rate)) : 1; }
            else p.target = p.value;
        });
        return {};
    });

    n->setMethod("prop", [this] (Args a) -> juce::var {
        Node* dest = &node(a.arguments[0]);
        const auto key = a.arguments[1].toString();
        const juce::var value = a.arguments[2];
        queue([=] {
            const auto text = value.toString().toStdString();
            if (key == "channels") dest->explicitChannels = (int) value;
            else if (key == "oversample") { if (dest->type == Type::Shaper) static_cast<ShaperNode*>(dest)->twice = text != "none"; }
            else if (key == "type") {
                if (dest->type == Type::Biquad) static_cast<BiquadNode*>(dest)->kind = text;
                if (dest->type == Type::Osc) static_cast<OscNode*>(dest)->kind = text;
            } else if (key == "start" && dest->type == Type::Osc) static_cast<OscNode*>(dest)->running = (int) value != 0;
        });
        return {};
    });

    n->setMethod("curve", [this] (Args a) -> juce::var {
        Node* dest = &node(a.arguments[0]);
        auto curve = std::make_shared<std::vector<float>>();
        if (auto* array = a.arguments[1].getArray())
            for (auto& v : *array) curve->push_back((float) (double) v);
        queue([=] { static_cast<ShaperNode*>(dest)->curve.swap(*curve); });
        return {};
    });

    n->setMethod("impulse", [this] (Args a) -> juce::var {
        Node* dest = &node(a.arguments[0]);
        const auto kind = a.arguments[1].toString().toStdString();
        auto built = std::make_shared<std::unique_ptr<std::array<Convolver, 2>>>();
        if (! kind.empty()) {
            const double rev = a.arguments[2], damp = a.arguments[3];
            const bool lightMode = a.arguments[4], mono = a.arguments[5];
            const std::string key = kind + std::to_string(std::lround(rev * 10)) + ":" + std::to_string(std::lround(damp * 10))
                                  + (lightMode ? "L" : "F") + (mono ? "1" : "2") + std::to_string((int) sr);
            auto& cached = impulses[key];
            if (cached == nullptr) {
                if (impulses.size() > 18) { auto keep = key; impulses.clear(); }
                impulses[key] = std::make_shared<const Impulse>(makeImpulse(sr, kind, rev, damp, lightMode, mono));
            }
            const auto ir = impulses[key];
            *built = std::make_unique<std::array<Convolver, 2>>();
            for (int c = 0; c < 2; ++c) (**built)[(size_t) c].prepare(ir->ch[std::min(c, ir->channels - 1)]);
        }
        queue([=] { static_cast<ConvolverNode*>(dest)->engine.swap(*built); });
        return {};
    });

    n->setMethod("ps3", [this] (Args a) -> juce::var {
        Node* dest = &node(a.arguments[0]);
        std::array<double, 7> v;
        for (int i = 0; i < 7; ++i) v[(size_t) i] = a.arguments[i + 1];
        queue([=] { static_cast<Ps3Node*>(dest)->ps3.setParams((int) v[0], v[1], v[2], v[3], v[4], v[5], v[6]); });
        return {};
    });

    engine->registerNativeObject("native", n);
}

} // namespace fx
