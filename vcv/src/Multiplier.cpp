// Analog Computer "Compumedic" — MULTIPLIER card (module 02)
// Spec: docs/modules/02-multiplier.md ; schematic Fig 6-7 (DWG 144 1297)
//
// Hardware: sealed Hybrid Systems #107C four-quadrant transconductance hybrid does
// out = X*Y/10 (no diodes in the signal path); buffer MC1439G with compensation caps
// (C1 2200pF, C2/C3 0.025uF, C4 10pF) band-limits the output -> finite bandwidth (lag).
// BALANCE pot (20K + 1K) nulls the hybrid's output offset. Buffer rails at ±15 V;
// card lamp past ±10 V. Panel jacks: 1=X, 2=OUT, 3=Y, 4=GND (printed only).
// VCV: out = clamp(X*Y/10 + OFFSET, ±10 V) through a 1-pole lowpass (~30 kHz, the
// compensation lag). X/Y inputs sum poly channels (10K input impedance on hardware,
// ideal here). Panel art (svg/Multiplier.svg) shows no lamp -> no OVERLOAD light.

#include "plugin.hpp"


struct Multiplier : Module {
	enum ParamId {
		OFFSET_PARAM,	// BALANCE pot (nulls hybrid output offset)
		PARAMS_LEN
	};
	enum InputId {
		X_INPUT,	// jack 1
		Y_INPUT,	// jack 3
		INPUTS_LEN
	};
	enum OutputId {
		OUT_OUTPUT,	// jack 2
		OUTPUTS_LEN
	};

	// 1-pole lowpass state (buffer compensation lag, fc ≈ 30 kHz)
	float lpState = 0.f;

	Multiplier() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, 0);
		configParam(OFFSET_PARAM, -10.f, 10.f, 0.f, "Balance (offset)", " V");
		configInput(X_INPUT, "X (jack 1, 10K input)");
		configInput(Y_INPUT, "Y (jack 3, 10K input)");
		configOutput(OUT_OUTPUT, "Out (jack 2) = X*Y/10");
	}

	void process(const ProcessArgs& args) override {
		float x = inputs[X_INPUT].getVoltageSum();
		float y = inputs[Y_INPUT].getVoltageSum();

		// four-quadrant hybrid: X*Y/10, plus offset null, clamped to the ±10 V machine unit
		float out = math::clamp(x * y / 10.f + params[OFFSET_PARAM].getValue(), -10.f, 10.f);

		// buffer compensation: 1-pole lowpass, fc ≈ 30 kHz
		const float fc = 30000.f;
		float alpha = args.sampleTime / (1.f / (2.f * M_PI * fc) + args.sampleTime);
		lpState += alpha * (out - lpState);
		out = lpState;

		outputs[OUT_OUTPUT].setVoltage(out);
		outputs[OUT_OUTPUT].setChannels(1);
	}
};


struct MultiplierWidget : ModuleWidget {
	MultiplierWidget(Multiplier* module) {
		setModule(module);
		// Hand-made skin per the card photo (res/Multiplier.svg, 150x380 px = 10 HP, paths only)
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Multiplier.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with res/Multiplier.svg
		addInput(createInputCentered<BananaPort>(mm2px(Vec(12.53f, 21.00f)), module, Multiplier::X_INPUT)); // SVG 37,62
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(36.24f, 19.98f)), module, Multiplier::OUT_OUTPUT)); // SVG 107,59
		addInput(createInputCentered<BananaPort>(mm2px(Vec(12.87f, 69.09f)), module, Multiplier::Y_INPUT)); // SVG 38,204
		// jack 4 GND printed only
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(25.37f, 92.46f)), module, Multiplier::OFFSET_PARAM)); // SVG 74.9,273
	}
};


Model* modelMultiplier = createModel<Multiplier, MultiplierWidget>("Multiplier");
