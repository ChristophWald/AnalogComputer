// Analog Computer "Compumedic" — FUNCTION GENERATOR card (module 01)
// Spec: docs/modules/01-function-gen.md
//
// Hardware: UJT relaxation oscillator (Fig 3-1): constant current charges a selected
// capacitor -> linear ramp; at the UJT peak-point the cap discharges (flyback) ->
// sawtooth (positive slope). A comparator (Q4) on the ramp's zero crossings gives a
// square wave of the same frequency. SHAPE switch picks saw/square, AMPLITUDE pot
// (voltage divider) scales 0-20 V p-p. COARSE toggle: 0.5-5 / 5-50 / 50-500 Hz ranges,
// FINE pot sets frequency within the range (f = fmin * 10^fine).
// VCV: phase accumulator = the ideal integrator (constant current into C = linear ramp);
// wrap at the peak = UJT discharge. Panel art: single OUTPUT jack (the hardware's GND
// jack 2 was removed from the panel by design change; Rack inputs are ground-referenced
// implicitly). Clamp ±10 V (saturation lamp removed by design change).

#include "plugin.hpp"


struct FunctionGen : Module {
	enum ParamId {
		COARSE_PARAM,
		FINE_PARAM,
		AMPLITUDE_PARAM,
		SHAPE_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		INPUTS_LEN
	};
	enum OutputId {
		OUT_OUTPUT,		// panel jack 1 (OUTPUT); the only jack on the panel
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	float phase = 0.f;
	bool discharging = false;	// UJT flyback: cap discharges through R1 (100R), tau = R1*C
	dsp::SchmittTrigger sqTrig;

	FunctionGen() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		// CKSSThree: value 2 renders as the UPPER position, value 0 as the lower.
		// Panel labels read top->bottom 0.5-5 / 5-50 / 50-500, so labels are listed
		// bottom->top here (labels[value]).
		configSwitch(COARSE_PARAM, 0.f, 2.f, 1.f, "Frequency coarse (Hz)", {"50-500", "5-50", "0.5-5"});
		configParam(FINE_PARAM, 0.f, 1.f, 0.5f, "Frequency fine");
		configParam(AMPLITUDE_PARAM, 0.f, 20.f, 16.f, "Amplitude", " V p-p");
		configSwitch(SHAPE_PARAM, 0.f, 1.f, 0.f, "Output shape", {"Sawtooth", "Square"});
		configOutput(OUT_OUTPUT, "Out");
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;
		// Upper switch position (value 2) = slowest range 0.5-5 Hz, lowest = fastest.
		int coarse = 2 - (int) params[COARSE_PARAM].getValue();
		static const float fmin[3] = {0.5f, 5.f, 50.f};
		float f = fmin[coarse] * std::pow(10.f, params[FINE_PARAM].getValue());

		// Ramp: constant current into C (linear). At the UJT peak point (phase = 1)
		// the cap discharges through R1 = 100R -> exponential retrace, tau = R1*C.
		// C per COARSE range (schematic Fig 6-2: C2 33u, C4 5u, C5 0.5u).
		static const float capRange[3] = {33e-6f, 5e-6f, 0.5e-6f};
		float tau = 100.f * capRange[coarse];	// flyback time constant
		if (discharging) {
			phase *= std::exp(-dt / tau);
			if (phase < 0.001f) {
				phase = 0.f;
				discharging = false;
			}
		}
		else {
			phase += f * dt;
			if (phase >= 1.f)
				discharging = true;	// UJT fires at peak point
		}

		float saw = 2.f * phase - 1.f;	// -1..+1 MU, positive slope
		// comparator Q4: zero crossing of the amplified ramp, small hysteresis.
		// NB: process() returns true only on the rising EDGE (one-sample impulse);
		// the output level is the trigger state -> use isHigh() for a 50% square.
		sqTrig.process(saw, -0.02f, 0.02f);
		bool sq = sqTrig.isHigh();
		float wave = (params[SHAPE_PARAM].getValue() > 0.5f) ? (sq ? 1.f : -1.f) : saw;

		float out = wave * params[AMPLITUDE_PARAM].getValue() * 0.5f;	// 0-20 V p-p -> ±10 V
		out = math::clamp(out, -10.f, 10.f);

		outputs[OUT_OUTPUT].setVoltage(out);
		outputs[OUT_OUTPUT].setChannels(1);
	}
};


// Switches with the universal switch art (res/Switch*.svg) as frames, instead of
// the standard VCV CKSSThree/CKSS graphic drawn over the panel art.
struct FgSwitch3 : app::SvgSwitch {	// COARSE: value 0=lowest(down) 1=middle 2=upper(up)
	FgSwitch3() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchDown.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchMiddle.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchUp.svg")));
	}
};
struct FgSwitch2 : app::SvgSwitch {	// SHAPE: 0=Sawtooth(down) 1=Square(up)
	FgSwitch2() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchDown.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchUp.svg")));
	}
};

struct FunctionGenWidget : ModuleWidget {
	FunctionGenWidget(FunctionGen* module) {
		setModule(module);
		// Hand-made skin in the same style as the other cards (res/FunctionGen.svg,
		// 150x380 px = 10 HP, paths only). Single OUTPUT jack; bottom row centered.
		setPanel(createPanel(asset::plugin(pluginInstance, "res/FunctionGen.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with res/FunctionGen.svg
		// (user artwork, 150x380 px = 10 HP; one jack: OUTPUT port, row centered horizontally).
		addParam(createParamCentered<FgSwitch3>(mm2px(Vec(24.38f, 19.30f)), module, FunctionGen::COARSE_PARAM)); // SVG 72,57
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(24.38f, 43.01f)), module, FunctionGen::FINE_PARAM)); // SVG 72,127
		addParam(createParamCentered<FgSwitch2>(mm2px(Vec(21.54f, 68.76f)), module, FunctionGen::SHAPE_PARAM)); // SVG 63.6,203
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(24.04f, 90.77f)), module, FunctionGen::AMPLITUDE_PARAM)); // SVG 71,268
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(33.05f, 67.41f)), module, FunctionGen::OUT_OUTPUT)); // SVG 97.6,199 (sole jack; row centered)
	}
};


Model* modelFunctionGen = createModel<FunctionGen, FunctionGenWidget>("FunctionGen");
