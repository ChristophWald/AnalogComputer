// Analog Computer "Compumedic" — COMPARATOR card (module 06)
// Spec: docs/modules/06-comparator.md
// A = inverting input, B = non-inverting. Out = +10 V if A<B else -10 V (hard rails,
// no soft knee — the diodes are always conducting). Schmitt hysteresis avoids chatter.
// BALANCE trim -> real threshold OFFSET on B (±10 V). GND jack printed only.

#include "plugin.hpp"


struct Comparator : Module {
	enum ParamId {
		OFFSET_PARAM,
		HYST_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		A_INPUT,
		B_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		OUT_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		OVERLOAD_LIGHT,
		LIGHTS_LEN
	};

	LampTimer lamp;
	float state[PORT_MAX_CHANNELS] = {};	// last output per channel, init -10 V

	Comparator() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(OFFSET_PARAM, -10.f, 10.f, 0.f, "Offset (threshold on B)", " V");
		configParam(HYST_PARAM, 0.f, 0.1f, 0.005f, "Hysteresis", " V");
		configInput(A_INPUT, "A (inverting)");
		configInput(B_INPUT, "B (non-inverting)");
		configOutput(OUT_OUTPUT, "Out (+10 V if A<B else -10 V)");
		configLight(OVERLOAD_LIGHT, "Saturated (output at a rail)");
		for (int c = 0; c < PORT_MAX_CHANNELS; c++)
			state[c] = -10.f;
	}

	void process(const ProcessArgs& args) override {
		int channels = std::max(1, std::max(inputs[A_INPUT].getChannels(), inputs[B_INPUT].getChannels()));
		float offset = params[OFFSET_PARAM].getValue();
		float hyst = params[HYST_PARAM].getValue();
		bool saturated = false;

		for (int c = 0; c < channels; c++) {
			float diff = inputs[A_INPUT].getVoltage(c) - (inputs[B_INPUT].getVoltage(c) + offset);
			float out = state[c];
			if (diff > hyst)
				out = -10.f;
			else if (diff < -hyst)
				out = 10.f;
			state[c] = out;
			outputs[OUT_OUTPUT].setVoltage(out, c);
			saturated = saturated || (std::fabs(out) >= 10.f);
		}
		outputs[OUT_OUTPUT].setChannels(channels);

		float lightTime = lamp.process(args.sampleTime);
		if (lightTime >= 0.f) {
			lights[OVERLOAD_LIGHT].setBrightnessSmooth(saturated, lightTime);
		}
	}
};


struct ComparatorWidget : ModuleWidget {
	ComparatorWidget(Comparator* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Comparator.svg")));

		// mm positions — keep in sync with res/Comparator.svg (user artwork, 150x380 px = 10 HP)
		// jacks: 1=A (SVG 38,87), 2=OUT (112,87), 3=B (39,231), 4=GND (112,231) printed only.
		// No knob/lamp is printed on the card art, so the saturation light sits inside the
		// op-amp triangle (SVG 75,168) and the BALANCE->OFFSET knob below it (SVG 75,285).
		addInput(createInputCentered<BananaPort>(mm2px(Vec(12.87f, 29.46f)), module, Comparator::A_INPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(37.93f, 29.46f)), module, Comparator::OUT_OUTPUT));
		addInput(createInputCentered<BananaPort>(mm2px(Vec(13.21f, 78.22f)), module, Comparator::B_INPUT));
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(24.38f, 53.62f)), module, Comparator::OVERLOAD_LIGHT)); // SVG 72,158.3 — lamp bezel centered in the triangle
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(25.40f, 96.52f)), module, Comparator::OFFSET_PARAM));
	}
};


Model* modelComparator = createModel<Comparator, ComparatorWidget>("Comparator");
