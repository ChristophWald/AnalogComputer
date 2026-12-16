// Analog Computer "Compumedic" — SUMMER card as a VCV Rack v2 module (draft)
// Behavior spec: docs/modules/05-summer.md
//
// Hardware: inverting op-amp summer, 9 inputs (jacks 5-13) into the summing junction
// through series chains of 10K resistors: J5-J7 via 10K, J8-J10 via 10K+10K,
// J11-J13 via 10K+10K+10K; 10K feedback -> gains 1, 1/2, 1/3 per group,
// Vout = -(V5+V6+V7) - (V8+V9+V10)/2 - (V11+V12+V13)/3.
// Diode clamp at ±10 V with saturation lamp. Jacks 2-4 are three paralleled outputs,
// jack 1 is ground (dropped in VCV — unconnected inputs already read 0 V).
// VCV adaptation: the BALANCE calibration trim becomes a real user offset (±10 V).

#include "plugin.hpp"


struct Summer : Module {
	enum ParamId {
		OFFSET_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		ENUMS(IN_INPUT, 9),
		INPUTS_LEN
	};
	enum OutputId {
		ENUMS(OUT_OUTPUT, 3),
		OUTPUTS_LEN
	};
	enum LightId {
		OVERLOAD_LIGHT,
		LIGHTS_LEN
	};

	LampTimer lamp;

	// input resistors to the summing junction (series 10K chains per panel jack 5-13)
	static constexpr double RIN[9] = {10e3, 10e3, 10e3, 20e3, 20e3, 20e3, 30e3, 30e3, 30e3};
	static constexpr double RF = 10e3;	// feedback resistor -> gain = RF/RIN per input

	// Diode output limiter (CR1/CR2) against the ±10 V reference rails, as on the card:
	// Diode clamp (±10 V soft knee, ±10.7 V ceiling) shared via plugin.hpp::diodeClamp.
	// Manual: diodes "limit the output to approximately ±10 volts".

	Summer() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		// VCV adaptation of the BALANCE trim: real offset, ±10 V (1 machine unit), center = 0.
		// TODO: center detent on the knob (ParamQuantity snap) if desired.
		configParam(OFFSET_PARAM, -10.f, 10.f, 0.f, "Offset", " V");
		for (int i = 0; i < 9; i++)
			configInput(IN_INPUT + i, string::f("In J%d (%dK)", i + 5, (int) (RIN[i] / 1e3))); // panel numbering 5-13
		for (int i = 0; i < 3; i++)
			configOutput(OUT_OUTPUT + i, string::f("Out %d", i + 2)); // panel numbering 2-4
		configLight(OVERLOAD_LIGHT, "Overload (amplifier output exceeds ±10 V)");

	}

	void process(const ProcessArgs& args) override {
		// 9 inputs weighted by their 10K-chain input resistors (gain RF/RIN: 1, 1/2, 1/3);
		// a poly cable sums its channels, like a mult.
		// Unconnected input = 0 V, same as an open jack on the hardware.
		double sum = 0.0;
		for (int i = 0; i < 9; i++)
			sum += inputs[IN_INPUT + i].getVoltageSum() / RIN[i];

		// Inverting summer (feedback RF); offset applied after inversion.
		float raw = (float) (-RF * sum) + params[OFFSET_PARAM].getValue();

		// Diode limiter in the module — Rack's engine does not clip port voltages
		// (only the audio DAC does), so the ±10 V machine-unit limit lives here.
		// Overload lamp lights as soon as the diodes conduct, i.e. |raw| > 10 V.
		bool overload = std::fabs(raw) > HW_CLAMP_RAIL;
		float out = diodeClamp(raw);

		for (int i = 0; i < 3; i++) {
			outputs[OUT_OUTPUT + i].setVoltage(out);
			outputs[OUT_OUTPUT + i].setChannels(1);
		}

		float lightTime = lamp.process(args.sampleTime);
		if (lightTime >= 0.f) {
			lights[OVERLOAD_LIGHT].setBrightnessSmooth(overload, lightTime);
		}
	}
};

constexpr double Summer::RIN[9];


struct SummerWidget : ModuleWidget {
	SummerWidget(Summer* module) {
		setModule(module);
		// Single faithful skin — hand-made artwork replicating the original card
		// (res/Summer.svg, 150x380 px = 10 HP, NanoSVG-safe: paths only, no <text>).
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Summer.svg")));

		// Corner screws are drawn in the SVG itself (Phillips, like the original card).

		// Widget positions in mm = SVG px / 2.952756 — measured from res/Summer.svg.
		// Jack 1 (ground, SVG 74,54) is printed on the panel only, no port (VCV adaptation).
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(11.11f, 29.60f)), module, Summer::OFFSET_PARAM)); // SVG 32.8,87.4
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(24.38f, 55.32f)), module, Summer::OVERLOAD_LIGHT)); // SVG 72,163.3 — lamp bezel centered in the triangle

		// output jacks 2,3,4 (SVG px 112,54 / 74,91 / 112,91)
		const float outPos[3][2] = {{37.95f, 18.29f}, {25.08f, 30.82f}, {37.95f, 30.82f}};
		for (int i = 0; i < 3; i++)
			addOutput(createOutputCentered<BananaPort>(mm2px(Vec(outPos[i][0], outPos[i][1])), module, Summer::OUT_OUTPUT + i));

		// input jacks 5-13: 3 columns x 3 rows (SVG px x=38,74,112 · y=233,268,304)
		const float inX[3] = {12.88f, 25.08f, 37.95f};
		const float inY[3] = {78.92f, 90.77f, 103.00f};
		for (int i = 0; i < 9; i++)
			addInput(createInputCentered<BananaPort>(mm2px(Vec(inX[i % 3], inY[i / 3])), module, Summer::IN_INPUT + i));
	}
};


Model* modelSummer = createModel<Summer, SummerWidget>("Summer");
