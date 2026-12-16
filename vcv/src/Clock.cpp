// Analog Computer "Compumedic" — LOGIC CLOCK as a standalone 5 HP module (75x380 px), holding
// only the logic-clock part of the command panel's REPETITIVE OPERATION section
// (res/CommandPanel.svg, rep-op offset 270: LOGIC CLOCK OUTPUT jack 6, range toggle
// .01-.1 s / .1-1 s, fine knob). Panel: res/Clock.svg (75x380 px = 5 HP).
//
// Same behavior as the command panel's clock (spec ¶3-9): UJT oscillator, range toggle
// selects 10-100 Hz (.01-.1 s) or 1-10 Hz (.1-1 s), fine knob interpolates log10 within
// the decade. On each cycle the LOGIC CLOCK OUTPUT jack emits a +10 V pulse (1.5 ms)
// and the internal backplane clock tick (g_bus.clockTick) increments — the A/D
// converter's normalled CLOCK input follows it (Table 2-9 idx 3).

#include "plugin.hpp"


struct Clock : Module {
	enum ParamId {
		RANGE_PARAM,	// 0 = .01-.1 s (10-100 Hz), 1 = .1-1 s (1-10 Hz)
		FREQ_PARAM,		// 0..1 log interpolation within the decade
		PARAMS_LEN
	};
	enum InputId {
		INPUTS_LEN
	};
	enum OutputId {
		CLOCK_OUT_OUTPUT,	// LOGIC CLOCK OUTPUT jack 6 (to A/D CLOCK)
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	float clockPhase = 0.f;
	float clockPulse = 0.f;	// remaining seconds of the +10 V output pulse

	Clock() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(RANGE_PARAM, 0.f, 1.f, 0.f, "Logic clock range", {".01-.1 sec", ".1-1 sec"});
		configParam(FREQ_PARAM, 0.f, 1.f, 0.5f, "Logic clock frequency");
		configOutput(CLOCK_OUT_OUTPUT, "Logic clock output (to A/D CLOCK)");
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;
		float fmin = params[RANGE_PARAM].getValue() > 0.5f ? 1.f : 10.f;
		float f = fmin * std::pow(10.f, params[FREQ_PARAM].getValue());
		clockPhase += f * dt;
		if (clockPhase >= 1.f) {
			clockPhase -= 1.f;
			clockPulse = 1.5f / 1000.f;
			g_bus.clockTick.fetch_add(1);	// backplane: A/D CLOCK normalled to this
		}
		if (clockPulse > 0.f)
			clockPulse -= dt;
		outputs[CLOCK_OUT_OUTPUT].setVoltage(clockPulse > 0.f ? 10.f : 0.f);
		outputs[CLOCK_OUT_OUTPUT].setChannels(1);
	}
};


// Two-position toggle with the universal switch art (res/Switch*.svg) as frames,
// instead of the standard VCV CKSS graphic drawn over the panel art.
// NOTE frame order: on res/Clock.svg the ".01-.1 SEC" label sits ABOVE the switch and
// ".1-1 SEC" below, so value 0 (".01-.1 sec") must render lever UP and value 1
// (".1-1 sec") lever DOWN — frames are swapped relative to the AD/DA toggles.
struct ClockSwitch2 : app::SvgSwitch {
	ClockSwitch2() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchUp.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchDown.svg")));
	}
};


struct ClockWidget : ModuleWidget {
	ClockWidget(Clock* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Clock.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with res/Clock.svg:
		// LOGIC CLOCK OUTPUT jack SVG (36.67,115.87), range toggle SVG (36.51,153.55),
		// freq knob SVG (35.97,203.75)
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(36.668743f, 115.87298f) / 2.952756f), module, Clock::CLOCK_OUT_OUTPUT));
		addParam(createParamCentered<ClockSwitch2>(mm2px(Vec(36.50685f, 153.5492f) / 2.952756f), module, Clock::RANGE_PARAM));
		addParam(createParamCentered<RoundHugeBlackKnob>(mm2px(Vec(35.968861f, 203.74719f) / 2.952756f), module, Clock::FREQ_PARAM));
	}
};


Model* modelClock = createModel<Clock, ClockWidget>("Clock");
