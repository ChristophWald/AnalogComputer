// Analog Computer "Compumedic" — SUMMER/INTEGRATOR card (module 08)
// Spec: docs/modules/08-summer-integrator.md; manual Table 2-8, ¶3-13..3-15;
//       schematic Fig 6-6 area + parts list 1441333; panel photo integrator_summer.png
//
// Hardware: one op-amp, two FET switches (Q1 2N4339 integrate, Q2 2N4861 reset),
// saturation detector Q3 MC1439G + lamp, CR1-8 IN914 output clamp diodes.
//   8 input jacks: J1,J2,J14,J15 through 910K+97.6K (series), J4,J5,J11,J12 through 97.6K
//   IC jacks J7,J8 through 100K; feedback C1 = 0.001 µF (J9/J10 add bottle caps in
//   parallel), R9 = 10 MEG across the cap (leakage), reset feedback R13 = 100K.
//   Mode (OPERATE/HOLD/RESET) comes from the rep-op section over the internal
//   backplane — NO front-panel jack on the real card.
//
// VCV adaptations:
//  - Backplane = plugin-global MachineBus g_bus (RepOp 07 writes it; default OPERATE).
//  - Bottle capacitors on J9/J10 are internalized (VCV cables are ideal): ONE shared
//    chooser bridges both jacks — right-click either cap jack, pick a bottle; both jack
//    rings are tinted with its color (the two-jack bridging visualization).
//  - Ground jacks J3/J6 are printed only (unconnected input = 0 V already).
//  - BALANCE knob = full user offset ±10 V, center detent (like 04/05/06; hardware 20K trim was a mV drift-null, widened on request 2026-11-30).
//
// DSP: trapezoidal (Tustin) solve per sample.
//   OPERATE: dv/dt = -(i/C) - v/(R9·C),  i = Σ Vin/Rin   (leaky integrator)
//   RESET:   v -> -R13·i  with τ = R13·C  (cap discharged through feedback R)
//   HOLD:    dv/dt = -v/(R9·C)           (leakage drift only)
//   Output port = diodeClamp(v + balance) — CR1-8 clamp ±10 V soft knee, ceiling
//   ±10.7 V, OVERLOAD lamp past ±10 V. The integrator state is clamped to the same
//   ±10.7 V ceiling: on the real card the diodes clamp the output node and the cap
//   sits between that node and the summing junction, so the cap voltage cannot
//   exceed the clamp (no windup beyond ±10.7 V).

#include "plugin.hpp"


struct SummerIntegrator : Module {
	enum ParamId {
		BALANCE_PARAM,		// full offset knob ±10 V (like 04/05/06), center detent = 0
		CAP_PARAM,		// shared bottle-cap chooser bridging J9/J10: 0 none, 1..4 bottles
		PARAMS_LEN
	};
	enum InputId {
		ENUMS(IN_INPUT, 8),	// panel jacks J1,J2,J4,J5 (top), J11,J12,J14,J15 (bottom)
		IC_7_INPUT,		// panel jack J7 (initial condition, 100K)
		IC_8_INPUT,		// panel jack J8 (initial condition, 100K)
		CAP_9_INPUT,		// panel jack J9 (capacitance; bottle chosen via menu)
		CAP_10_INPUT,		// panel jack J10 (bridged with J9 — same chooser)
		INPUTS_LEN
	};
	enum OutputId {
		OUT_13_OUTPUT,		// panel jack J13
		OUT_16_OUTPUT,		// panel jack J16 (paralleled with J13)
		OUTPUTS_LEN
	};
	enum LightId {
		OVERLOAD_LIGHT,
		LIGHTS_LEN
	};

	// input resistors to the summing node (parts list 1441333: R1-R4 910K; on J1,J2,J14,J15
	// a 97.6K (R3/5/6/8) sits IN SERIES with the 910K → 1007.6K total; J4,J5,J11,J12 are 97.6K alone)
	static constexpr double RIN[8] = {910e3 + 97.6e3, 910e3 + 97.6e3, 97.6e3, 97.6e3, 97.6e3, 97.6e3, 910e3 + 97.6e3, 910e3 + 97.6e3};
	static const int JACKNUM[8];	// panel jack numbers for port names
	static constexpr double RIN_IC = 100e3;	// IC jacks J7/J8
	static constexpr double C0 = 1e-9;		// internal feedback cap C1 = .001 MFD
	static constexpr double R9 = 10e6;		// leakage across the cap
	static constexpr double R13 = 100e3;		// reset feedback resistor

	// bottle capacitor choices for the J9/J10 bridge (colors per Compumedic accessories)
	enum Cap {
		CAP_NONE,	// white — internal .001 µF only
		CAP_C001,	// black  0.01 µF
		CAP_C01,	// brown  0.1 µF
		CAP_1U,		// orange 1 µF
		CAP_10U,	// blue   10 µF
		CAP_LEN
	};
	// names/colors of the plugs live in the shared table in plugin.hpp (bottlePlugName/bottlePlugRGB)
	static double capC(int c) {
		switch (c) {
			case CAP_C001: return 1e-8;
			case CAP_C01: return 1e-7;
			case CAP_1U: return 1e-6;
			case CAP_10U: return 1e-5;
			default: return 0.0;
		}
	}

	// CR1-8 IN914 limiter: shared diodeClamp() from plugin.hpp (±10 V soft knee,
	// ±10.7 V ceiling); the ceiling also clamps the integrator state (cap voltage).
	static constexpr float CEILING = HW_CLAMP_CEILING;

	LampTimer lamp;
	Realism realism;	// right-click menu toggles: cap leakage / amp drift
	float vout = 0.f;	// integrator state (unclamped output of the amp core)
	double iPrev = 0.0, uPrev = 0.0;	// trapezoidal history (input current / reset target)
	int lastMode = -1;

	SummerIntegrator() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(BALANCE_PARAM, -10.f, 10.f, 0.f, "BALANCE (offset)", " V");
		configParam(CAP_PARAM, 0.f, CAP_LEN - 1.f, CAP_NONE, "Bottle capacitor bridged J9-J10");
		for (int i = 0; i < 8; i++)
			configInput(IN_INPUT + i, string::f("In J%d (%s)", JACKNUM[i], RIN[i] > 1e6 ? "910K+97.6K" : (RIN[i] < 900e3 ? "100K" : "900K")));
		configInput(IC_7_INPUT, "Initial condition J7");
		configInput(IC_8_INPUT, "Initial condition J8");
		configInput(CAP_9_INPUT, "Capacitance J9");
		configInput(CAP_10_INPUT, "Capacitance J10");
		configOutput(OUT_13_OUTPUT, "Out J13");
		configOutput(OUT_16_OUTPUT, "Out J16");
		configLight(OVERLOAD_LIGHT, "Saturation (|out| > 10 V)");
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;
		int mode = g_bus.mode.load();	// 0=RESET 1=HOLD 2=OPERATE (backplane, from RepOp 07)

		// current into the summing node (virtual ground): i = Σ Vin/Rin
		double i = 0.0;
		for (int j = 0; j < 8; j++)
			i += inputs[IN_INPUT + j].getVoltageSum() / RIN[j];
		i += inputs[IC_7_INPUT].getVoltageSum() / RIN_IC;
		i += inputs[IC_8_INPUT].getVoltageSum() / RIN_IC;
		if (realism.ampDrift)	// residual amp bias/offset current ~5 µA into the summing node:
			i += 5e-6;	// with the 0.1 µF bottle (C≈0.101 µF) → ~50 V/s ramp, saturation in ~200 ms (APDX 1-12g)

		if (mode != lastMode) {	// re-seed trapezoidal history on mode switch
			iPrev = i;
			uPrev = -R13 * i;
			lastMode = mode;
		}

		double C = C0 + capC((int) std::round(params[CAP_PARAM].getValue()));
		double leak = realism.capLeak ? dt / (2.0 * R9 * C) : 0.0;	// dt/(2·R9·C) unless disabled

		if (mode == 2) {
			// OPERATE: Q1 closed — leaky integrator, Tustin:
			// v' = -i/C - v/(R9·C)  =>  v[n]·(1+leak) = v[n-1]·(1-leak) - (dt/2C)(i[n]+i[n-1])
			double a = dt / (2.0 * C);
			vout = (float) ((vout * (1.0 - leak) - a * (i + iPrev)) / (1.0 + leak));
			iPrev = i;
		}
		else if (mode == 0) {
			// RESET: Q2 closed — cap discharged through R13, output settles to -R13·i
			// (i.e. minus the IC voltage) with τ = R13·C; Tustin lowpass toward u:
			double u = -R13 * i;
			double b = dt / (2.0 * R13 * C);
			vout = (float) ((vout * (1.0 - b) + b * (u + uPrev)) / (1.0 + b));
			uPrev = u;
		}
		else {
			// HOLD: both FETs open — output holds, drifts via cap leakage R9 only
			vout = (float) (vout * (1.0 - leak) / (1.0 + leak));
		}

		// Cap voltage is limited by the CR1-8 clamp on the real card: clamp the state
		// to the diode ceiling (no windup), then BALANCE trim + diode clamp on the port
		vout = math::clamp(vout, -CEILING, CEILING);
		float raw = vout + params[BALANCE_PARAM].getValue();
		bool overload = std::fabs(raw) > HW_CLAMP_RAIL;
		float out = diodeClamp(raw);
		outputs[OUT_13_OUTPUT].setVoltage(out);
		outputs[OUT_13_OUTPUT].setChannels(1);
		outputs[OUT_16_OUTPUT].setVoltage(out);
		outputs[OUT_16_OUTPUT].setChannels(1);

		float lightTime = lamp.process(args.sampleTime);
		if (lightTime >= 0.f) {
			lights[OVERLOAD_LIGHT].setBrightnessSmooth(overload, lightTime);
		}
	}
};

const int SummerIntegrator::JACKNUM[8] = {1, 2, 4, 5, 11, 12, 14, 15};
constexpr double SummerIntegrator::RIN[8];
// Cap jacks use the shared BottlePort from plugin.hpp; J9 and J10 share ONE param
// (the bottle plug bridges both jacks), so both port rings tint with the same color.
// Local cap index -> canonical plug index (caps only): none=white, then black/brown/orange/blue.
static const int capPlugMap[SummerIntegrator::CAP_LEN] = {0, 3, 4, 5, 6};

struct SummerIntegratorWidget : ModuleWidget {
	SummerIntegratorWidget(SummerIntegrator* module) {
		setModule(module);
		// Faithful skin of the original card (res/SummerIntegrator.svg, 150x380 px = 10 HP,
		// master in svg/). Ground jacks J3/J6 printed only, no ports.
		setPanel(createPanel(asset::plugin(pluginInstance, "res/SummerIntegrator.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with svg/SummerIntegrator.svg (user art)
		// input jacks J1,J2,J4,J5 (SVG 39.5,53 / 74.5,52 / 39.5,87.5 / 74.5,87.5)
		const float inTop[4][2] = {{39.5f, 53.f}, {74.5f, 52.f}, {39.5f, 87.5f}, {74.5f, 87.5f}};
		for (int j = 0; j < 4; j++)
			addInput(createInputCentered<BananaPort>(mm2px(Vec(inTop[j][0], inTop[j][1]) / 2.952756f), module, SummerIntegrator::IN_INPUT + j));
		// input jacks J11,J12,J14,J15 (SVG 39.5,264 / 74.5,264 / 39.5,299 / 74.5,299)
		const float inBot[4][2] = {{39.5f, 264.f}, {74.5f, 264.f}, {39.5f, 299.f}, {74.5f, 299.f}};
		for (int j = 0; j < 4; j++)
			addInput(createInputCentered<BananaPort>(mm2px(Vec(inBot[j][0], inBot[j][1]) / 2.952756f), module, SummerIntegrator::IN_INPUT + 4 + j));
		// IC jacks J7, J8 (SVG 74.5,122.5 / 110,122.5)
		addInput(createInputCentered<BananaPort>(mm2px(Vec(74.5f, 122.5f) / 2.952756f), module, SummerIntegrator::IC_7_INPUT));
		addInput(createInputCentered<BananaPort>(mm2px(Vec(110, 122.5f) / 2.952756f), module, SummerIntegrator::IC_8_INPUT));
		// cap jacks J9, J10 (SVG 74.5,157.5 / 110,157.5) — shared bridged chooser
		BottlePort* p9 = createInputCentered<BottlePort>(mm2px(Vec(74.5f, 157.5f) / 2.952756f), module, SummerIntegrator::CAP_9_INPUT);
		p9->module = module;
		p9->paramId = SummerIntegrator::CAP_PARAM;
		p9->menuTitle = "Bottle capacitor (bridges J9-J10)";
		p9->map = capPlugMap;
		p9->count = SummerIntegrator::CAP_LEN;
		p9->firstName = "None (internal .001 µF)";
		addInput(p9);
		BottlePort* p10 = createInputCentered<BottlePort>(mm2px(Vec(110, 157.5f) / 2.952756f), module, SummerIntegrator::CAP_10_INPUT);
		p10->module = module;
		p10->paramId = SummerIntegrator::CAP_PARAM;
		p10->menuTitle = "Bottle capacitor (bridges J9-J10)";
		p10->map = capPlugMap;
		p10->count = SummerIntegrator::CAP_LEN;
		p10->firstName = "None (internal .001 µF)";
		addInput(p10);
		// output jacks J13, J16 (SVG 110,264 / 110,299)
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(110, 264) / 2.952756f), module, SummerIntegrator::OUT_13_OUTPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(110, 299) / 2.952756f), module, SummerIntegrator::OUT_16_OUTPUT));
		// BALANCE knob (SVG 43,194), saturation lamp in the triangle (SVG 100,211)
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(43, 194) / 2.952756f), module, SummerIntegrator::BALANCE_PARAM));
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(100, 211) / 2.952756f), module, SummerIntegrator::OVERLOAD_LIGHT));
	}

	void appendContextMenu(ui::Menu* menu) override {
		if (module)
			appendRealismMenu(menu, &((SummerIntegrator*) module)->realism);
	}
};


Model* modelSummerIntegrator = createModel<SummerIntegrator, SummerIntegratorWidget>("SummerIntegrator");
