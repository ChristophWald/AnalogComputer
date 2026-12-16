// Analog Computer "Compumedic" — A/D CONVERTER card (module 11)
// Spec: docs/modules/11-ad-converter.md; manual ¶1-19, Table 2-9 (Fig 2-9), ¶3-26..3-30,
//       Fig 6-10 schematic (p.6-15), APDX 1-14.
//
// Hardware: parallel-feedback SERVO A/D, always binary mode (¶3-27). On each CLOCK pulse
// the comparator (Q8) steers the 8-bit up/down counter (Q2/Q4) so the internal DAC (Q7 —
// the SAME binary DAC circuit as the D/A card, ¶3-30) approaches the analog input; when
// input and DAC output balance, the LSB toggles with each clock pulse (¶3-28). One count
// = 39.06 mV = 10 V/256 (Table 2-9; APDX 1-14: 5.0 V in -> lamp 128 lit, 2.5 V -> 64).
// Input impedance ~10K, accuracy ±1 LSB ±1% FS (¶1-19). Front panel (Fig 2-9): INPUT jack
// (J2), CLOCK jack (J8, takes the LOGIC CLOCK OUTPUT of control-panel section 07),
// POLARITY toggle (+/- selects sign of input), 8 bit OUTPUT jacks (weights 1..128, TTL
// levels through a clamp-diode protection network) and 8 red lamps showing the count.
//
// VCV adaptation:
//  - INPUT (J2) -> input port; POLARITY -> toggle param with the res/Switch*.svg art
//    ("+" converts positive inputs, "-" negative ones, i.e. effective v = POL * Vin
//    clamped to [0, +10 V] machine unit).
//  - CLOCK (J8) -> input port, rising edges via Schmitt trigger (0.5/2.0 V, same as the
//    D/A card's bit inputs — the logic-clock pulse is +10 V). The jack is NORMALLED to the
//    internal backplane: unpatched, the counter follows g_bus.clockTick (RepOp 07's logic
//    clock is hard-wired to the A/D on the real machine — see MachineBus in plugin.hpp);
//    patching a cable into CLOCK overrides the backplane (normalled-jack behavior).
//  - Servo step per clock edge: dac = count*LSB; if dac < v - LSB/2 -> count++ (sat 255),
//    if dac > v + LSB/2 -> count-- (sat 0), else HOLD. The ¶3-28 hardware dither (LSB
//    toggling at balance) is deliberately not modeled — it made lamp 1 blink with the
//    clock at 0 V in and showed 129 instead of 128 at 5 V in (user-reported bug).
//  - 8 bit outputs = TTL 0/5 V, so they patch 1:1 into module 10 (D/A) bit jacks, which
//    read > 2 V as logic 1 (weight 1 -> jack 1, ..., weight 128 -> jack 8, per APDX 1-14).
//  - 8 red lamps mirror the bit word.

#include "plugin.hpp"


struct ADConverter : Module {
	enum ParamId {
		POLARITY_PARAM,		// 0 = "-", 1 = "+" (Table 2-9 idx 4)
		PARAMS_LEN
	};
	enum InputId {
		IN_INPUT,		// INPUT jack J2 (analog voltage to convert)
		CLOCK_INPUT,		// CLOCK jack J8 (from LOGIC CLOCK OUTPUT, section 07)
		INPUTS_LEN
	};
	enum OutputId {
		ENUMS(BIT_OUTPUT, 8),	// bit jacks, weight 1<<i (labels 1,2,4,...,128)
		OUTPUTS_LEN
	};
	enum LightId {
		ENUMS(BIT_LIGHT, 8),	// red count lamps, same weights
		LIGHTS_LEN
	};

	static constexpr float LSB = HW_ADC_LSB;	// 39.06 mV per count (Table 2-9)
	static constexpr float TTL_HIGH = 5.f;		// TTL-compatible bit outputs

	dsp::SchmittTrigger clockTrig;
	LampTimer lamp;
	bool prevClk = false;
	unsigned lastBusTick = 0;
	int count = 0;				// 8-bit up/down counter state (0..255)

	ADConverter() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(POLARITY_PARAM, 0.f, 1.f, 1.f, "Polarity", {"-", "+"});
		configInput(IN_INPUT, "Analog in (J2)");
		configInput(CLOCK_INPUT, "Clock (J8 — normalled to logic clock of module 07)");
		for (int i = 0; i < 8; i++) {
			configOutput(BIT_OUTPUT + i, string::f("Bit %d (weight %d)", i + 1, 1 << i));
			configLight(BIT_LIGHT + i, string::f("Bit %d lamp", 1 << i));
		}
		clockTrig.reset();
	}

	void process(const ProcessArgs& args) override {
		// clock source: patched CLOCK jack wins (normalled), else the backplane bus
		unsigned busNow = g_bus.clockTick.load();
		int ticks = 0;
		if (inputs[CLOCK_INPUT].isConnected()) {
			bool clk = clockTrig.process(inputs[CLOCK_INPUT].getVoltage(), 0.5f, 2.0f);
			if (clk && !prevClk)
				ticks++;
			prevClk = clk;
		}
		else {
			ticks = (int) (busNow - lastBusTick);	// unsigned wrap is fine
		}
		lastBusTick = busNow;

		// effective input per POLARITY, clamped to the machine unit
		float vin = inputs[IN_INPUT].getVoltage();
		if (params[POLARITY_PARAM].getValue() < 0.5f)
			vin = -vin;
		vin = math::clamp(vin, 0.f, 10.f);

		// servo: steer the counter toward the input, one count per clock edge; at
		// balance (within ±LSB/2) the count HOLDS — no LSB dither (¶3-28), so the
		// lamps don't blink with the clock (0 V in -> count stays 0)
		for (int t = 0; t < ticks; t++) {
			float dac = count * LSB;
			if (dac < vin - LSB * 0.5f)
				count = std::min(count + 1, 255);
			else if (dac > vin + LSB * 0.5f)
				count = std::max(count - 1, 0);
			// else: hold — no dither
		}

		for (int i = 0; i < 8; i++) {
			bool b = (count >> i) & 1;
			outputs[BIT_OUTPUT + i].setVoltage(b ? TTL_HIGH : 0.f);
			outputs[BIT_OUTPUT + i].setChannels(1);
		}
		float lightTime = lamp.process(args.sampleTime);
		if (lightTime >= 0.f) {
			for (int i = 0; i < 8; i++)
				lights[BIT_LIGHT + i].setBrightnessSmooth((count >> i) & 1 ? 1.f : 0.f, lightTime);
		}
	}
};


// Two-position toggle with the universal switch art (res/Switch*.svg) as frames,
// instead of the standard VCV CKSS graphic drawn over the panel art.
// POLARITY: value 0="-" renders lever down, value 1="+" renders lever up.
struct AdSwitch2 : app::SvgSwitch {
	AdSwitch2() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchDown.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchUp.svg")));
	}
};


struct ADConverterWidget : ModuleWidget {
	ADConverterWidget(ADConverter* module) {
		setModule(module);
		// Panel artwork: user's svg/ADConverter.svg (150x380 px = 10 HP), copied to res/.
		setPanel(createPanel(asset::plugin(pluginInstance, "res/ADConverter.svg")));

		// Widget positions in mm = SVG px / 2.952756 — synced with res/ADConverter.svg.
		// left column: INPUT (42,87), POLARITY toggle (41,182), CLOCK (42,267)
		addInput(createInputCentered<BananaPort>(mm2px(Vec(42, 87) / 2.952756f), module, ADConverter::IN_INPUT));
		addParam(createParamCentered<AdSwitch2>(mm2px(Vec(41, 182) / 2.952756f), module, ADConverter::POLARITY_PARAM));
		addInput(createInputCentered<BananaPort>(mm2px(Vec(42, 267) / 2.952756f), module, ADConverter::CLOCK_INPUT));
		// right column: 8 rows, lamp x=79, bit jack x=114, weights 1..128 printed right of the jack
		const float bitY[8] = {52.f, 87.f, 124.f, 159.f, 195.f, 229.f, 265.f, 301.f};
		for (int i = 0; i < 8; i++) {
			addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(79, bitY[i]) / 2.952756f), module, ADConverter::BIT_LIGHT + i));
			addOutput(createOutputCentered<BananaPort>(mm2px(Vec(114, bitY[i]) / 2.952756f), module, ADConverter::BIT_OUTPUT + i));
		}
	}
};


Model* modelADConverter = createModel<ADConverter, ADConverterWidget>("ADConverter");
