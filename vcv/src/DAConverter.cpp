// Analog Computer "Compumedic" — D/A CONVERTER card (module 10)
// Spec: docs/modules/10-da-converter.md; Table 2-10: MODE switch UP = BIN, DOWN = BCD
// (max value 1 = lever up, so value 1 must mean BIN).
// 8 TTL bit inputs (jacks 1-8, weights 1..128) -> analog OUT (jack 9).
// MODE=BIN (up):   V = POL * 10 V * N/256   (39.06 mV/count)
// MODE=BCD (down): V = POL * 100 mV * (low nibble + 10*high nibble)  (0..9.9 V for valid BCD)
// Output clamped ±10 V (protection diodes). 8 lamps mirror the bit word.

#include "plugin.hpp"


struct DAConverter : Module {
	enum ParamId {
		MODE_PARAM,
		POLARITY_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		ENUMS(BIT_INPUT, 8),
		INPUTS_LEN
	};
	enum OutputId {
		OUT_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		ENUMS(BIT_LIGHT, 8),
		LIGHTS_LEN
	};

	dsp::SchmittTrigger bitTrig[8];	// TTL-ish thresholds
	LampTimer lamp;
	bool bits[8] = {};

	DAConverter() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		// value 1 = lever UP = BIN (Table 2-10), value 0 = down = BCD; default BIN/up
		configSwitch(MODE_PARAM, 0.f, 1.f, 1.f, "Mode", {"BCD", "BIN"});
		configSwitch(POLARITY_PARAM, 0.f, 1.f, 1.f, "Polarity", {"-", "+"});
		for (int i = 0; i < 8; i++) {
			configInput(BIT_INPUT + i, string::f("Bit %d (weight %d)", i + 1, 1 << i));
			bitTrig[i].reset();
		}
		configOutput(OUT_OUTPUT, "Analog out");
		for (int i = 0; i < 8; i++)
			configLight(BIT_LIGHT + i, string::f("Bit %d", i + 1));
	}

	void process(const ProcessArgs& args) override {
		int n = 0;
		for (int i = 0; i < 8; i++) {
			// NB: SchmittTrigger::process() returns the rising EDGE only — read the level
			// via isHigh(), otherwise bits[] is true for a single sample and both the lamps
			// (updated every 16 samples) and OUT miss it.
			bitTrig[i].process(inputs[BIT_INPUT + i].getVoltage(), 0.5f, 2.0f); // TTL-ish thresholds
			bits[i] = bitTrig[i].isHigh();
			if (bits[i])
				n |= (1 << i);
		}

		float v;
		if (params[MODE_PARAM].getValue() > 0.5f) {
			v = n * HW_ADC_LSB;			// BIN (switch up): 39.06 mV per binary count
		} else {
			int low = n & 0xF, high = (n >> 4) & 0xF;
			v = 0.1f * (low + 10 * high);	// BCD (switch down): 100 mV per BCD count
		}
		if (params[POLARITY_PARAM].getValue() < 0.5f)
			v = -v;
		v = math::clamp(v, -10.f, 10.f);	// protection diodes
		outputs[OUT_OUTPUT].setVoltage(v);
		outputs[OUT_OUTPUT].setChannels(1);

		if (lamp.process(args.sampleTime) >= 0.f) {
			for (int i = 0; i < 8; i++)
				lights[BIT_LIGHT + i].setBrightness(bits[i] ? 1.f : 0.f);
		}
	}
};


// Two-position toggles with the universal switch art (res/Switch*.svg) as frames,
// instead of the standard VCV CKSS graphic drawn over the panel art.
// Value 0 renders lever down, value 1 renders lever up (MODE: 0=BCD, 1=BIN;
// POLARITY: 0="-", 1="+").
struct DaSwitch2 : app::SvgSwitch {
	DaSwitch2() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchDown.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchUp.svg")));
	}
};


struct DAConverterWidget : ModuleWidget {
	DAConverterWidget(DAConverter* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/DAConverter.svg")));

		// mm positions — keep in sync with res/DAConverter.svg (user artwork, 150x380 px = 10 HP)
		// bit jacks 1-8: left column SVG x=42, y = 52,87,124,159,195,229,265,301
		// bit lamps: SVG x=77, same rows. OUT jack 5: SVG 114,177.
		// POLARITY toggle: SVG 114,86. MODE toggle: SVG 116,266.
		const float bitY[8] = {17.61f, 29.46f, 42.00f, 53.80f, 66.03f, 77.56f, 89.79f, 101.95f};
		for (int i = 0; i < 8; i++) {
			addInput(createInputCentered<BananaPort>(mm2px(Vec(14.22f, bitY[i])), module, DAConverter::BIT_INPUT + i));
			addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(26.07f, bitY[i])), module, DAConverter::BIT_LIGHT + i));
		}
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(38.61f, 59.95f)), module, DAConverter::OUT_OUTPUT));
		addParam(createParamCentered<DaSwitch2>(mm2px(Vec(38.61f, 29.12f)), module, DAConverter::POLARITY_PARAM));
		addParam(createParamCentered<DaSwitch2>(mm2px(Vec(39.29f, 90.09f)), module, DAConverter::MODE_PARAM));
	}
};


Model* modelDAConverter = createModel<DAConverter, DAConverterWidget>("DAConverter");
