// Hardware: open-loop op-amp, you patch the feedback yourself. 
// This card has NO output clamp diodes: it swings to the
// ±15 V rails, the red lamp only indicates |out| > 10 V (machine unit).
//
// VCV adaptations:
//  - Bottle plugs (series R / C in the patch path) are internalized per -IN jack:
//    right-click a -IN port to choose the component (white short, red 10K, yellow
//    100K, black 0.01µF, brown 0.1µF, orange 1µF, blue 10µF); a color dot at the
//    jack shows the selection. VCV cables are ideal, so the series element must
//    live at the jack. An unconnected jack contributes nothing (dangling plug).
//  - Feedback = a normal cable OUT -> -IN jack; the jack's component is Zf.
//  - BALANCE trim -> real OFFSET param ±10 V, applied after the amp core.
//
// DSP: per-sample circuit solve of the summing node with finite open-loop gain
// A = 1e5, trapezoidal (Tustin) companion model for capacitors. The feedback
// admittance is solved implicitly (self-consistent Vout), which keeps the loop
// stable; an explicit one-sample-delay loop with A=1e5 would oscillate.
// The self-feedback topology (which jacks carry our own OUT) is cached in fbMask
// and refreshed only on cable-edit events (onPortChange), not scanned per sample.

#include "plugin.hpp"


struct OpAmp : Module {
	enum ParamId {
		OFFSET_PARAM,
		ENUMS(COMP_PARAM, 5),	// hidden per-jack bottle-plug selectors (-IN 1,2,5 and +IN 7,8)
		PARAMS_LEN
	};
	enum InputId {
		ENUMS(IN_MINUS, 3),	// panel jacks 1, 2, 5
		ENUMS(IN_PLUS, 2),	// panel jacks 7, 8 (paralleled on the card)
		INPUTS_LEN
	};
	enum OutputId {
		OUT_OUTPUT,		// panel jack 6
		OUTPUTS_LEN
	};
	enum LightId {
		OVERLOAD_LIGHT,
		LIGHTS_LEN
	};

	// Bottle-plug component set (colors per the original Compumedic accessories)
	enum Component {
		COMP_SHORT,	// white — plain patch (very small R)
		COMP_10K,	// red
		COMP_100K,	// yellow
		COMP_C001,	// black  0.01 µF
		COMP_C01,	// brown  0.1 µF
		COMP_1U,	// orange 1 µF
		COMP_10U,	// blue   10 µF
		COMP_LEN
	};
	// names/colors of the plugs live in the shared table in plugin.hpp (bottlePlugName/bottlePlugRGB)
	static bool compIsCap(int c) {
		return c >= COMP_C001;
	}
	static double compR(int c) {
		switch (c) {
			case COMP_SHORT: return 0.1;
			case COMP_10K: return 1e4;
			default: return 1e5;	// COMP_100K
		}
	}
	static double compC(int c) {
		switch (c) {
			case COMP_C001: return 1e-8;
			case COMP_C01: return 1e-7;
			case COMP_1U: return 1e-6;
			default: return 1e-5;	// COMP_10U
		}
	}

	static constexpr double A = 1e5;	// open-loop gain (manual: ~1e5)
	static constexpr float RAIL = HW_RAIL;	// supply rails; no clamp diodes on this card
	static constexpr float MU = 10.f;	// machine unit; OVERLOAD lamp past ±10 V

	LampTimer lamp;
	Realism realism;	// right-click menu toggles: cap leakage / amp drift
	// Trapezoidal companion state per jack with a capacitive bottle plug (mono: poly
	// channels sum at the jack, like a mult into one bottle plug on the hardware).
	// capU = last cap voltage (jack - node), capI = last current (jack -> node)
	float capU[5] = {};
	float capI[5] = {};
	int lastMode = -1;
	float heldVout = 0.f;	// output frozen while bus mode = HOLD

	// Feedback topology cache: bit j = jack j (0..4, contiguous IN_MINUS+IN_PLUS) is
	// fed by a cable from our own OUT. Re-scanned only when a cable connect/disconnect
	// touches one of our ports (onPortChange, fired by the engine on both cable ends,
	// including during patch load) — the topology only changes at human speed, so
	// scanning every sample would burn mutex locks + hash lookups for nothing.
	std::atomic<bool> fbDirty{true};
	std::atomic<uint8_t> fbMask{0};
	std::vector<int64_t> cableIdBuf;	// reused scan buffer, no per-scan allocation

	OpAmp() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		// VCV adaptation of the BALANCE trim: real offset applied after the amp core
		// (input offset x open-loop gain would slam the rails), ±10 V, center 0.
		configParam(OFFSET_PARAM, -10.f, 10.f, 0.f, "Offset (BALANCE)", " V");
		const char* jackNames[5] = {"In - jack 1", "In - jack 2", "In - jack 5", "In + jack 7", "In + jack 8"};
		for (int i = 0; i < 5; i++) {
			configParam(COMP_PARAM + i, 0.f, COMP_LEN - 1.f, COMP_SHORT, string::f("Bottle plug %s", jackNames[i])); // white = no resistance
			if (i < 3)
				configInput(IN_MINUS + i, jackNames[i]);
			else
				configInput(IN_PLUS + (i - 3), jackNames[i]);
		}
		configOutput(OUT_OUTPUT, "Out jack 6");
		configLight(OVERLOAD_LIGHT, "Saturation (|out| > 10 V)");
	}

	void onPortChange(const PortChangeEvent& e) override {
		// Any cable edit on one of our ports may have created/removed a self-loop.
		// (A self-loop always toggles one of our input ports: inputs hold <= 1 cable,
		// so connect/disconnect of OUT->-IN never goes unnoticed.)
		fbDirty = true;
	}

	// Rebuilds fbMask from the patch cables. Called from process() only when fbDirty
	// was set, i.e. once per user cable edit — not per sample.
	void rescanFeedback() {
		uint8_t mask = 0;
		bool anyInput = false;
		for (int j = 0; j < 5; j++)
			anyInput |= inputs[j].isConnected();
		// Early-outs: no cable on our OUT, or nothing patched into any input,
		// means no self-loop can exist.
		if (anyInput && outputs[OUT_OUTPUT].isConnected()) {
			size_t n = APP->engine->getNumCables();
			cableIdBuf.resize(n);
			size_t filled = APP->engine->getCableIds(cableIdBuf.data(), n);
			for (size_t i = 0; i < filled; i++) {
				engine::Cable* cable = APP->engine->getCable(cableIdBuf[i]);
				if (!cable) continue;
				if (cable->inputModule == this && cable->outputModule == this &&
					cable->outputId == OUT_OUTPUT &&
					cable->inputId >= IN_MINUS && cable->inputId < INPUTS_LEN)
					mask |= 1 << cable->inputId;
			}
		}
		fbMask = mask;
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;

		// Which jacks are fed back from our own OUT jack? (OUT -> cable -> jack)
		// Cached bitmask, refreshed only after a cable edit (see onPortChange).
		if (fbDirty.exchange(false))
			rescanFeedback();
		uint8_t mask = fbMask;
		bool fb[5] = {};
		for (int j = 0; j < 5; j++)
			fb[j] = (mask >> j) & 1;

		float offset = params[OFFSET_PARAM].getValue();
		int busMode = g_bus.mode.load();	// 0=RESET 1=HOLD 2=OPERATE (RepOp 07 backplane)

		// Both input nodes are networks (op-amp inputs draw no current).
		// KCL at each node:  gall*V = rhs + gf*Vout  (feedback jacks carry Vout).
		// Mono per jack: poly channels sum (mult into one bottle plug).
		double pall = 0.0, prhs = 0.0, pf = 0.0;	// plus node (+IN 7,8)

		// Summing-node network. KCL at the node (op-amp input draws no current):
		//   gall * V- = rhs + gf * Vout
		// with Norton terms rhs = Σ (G·v - ieq) over non-feedback jacks and the
		// feedback jacks contributing G·Vout (their jack voltage IS the output).
		double gall = 0.0, rhs = 0.0, gf = 0.0;	// minus node (-IN 1,2,5)
		double G[5] = {}, ieq[5] = {}, v[5] = {};
		int comp[5] = {};
		for (int j = 0; j < 5; j++) {
			bool isMinus = j < 3;
			int inputId = isMinus ? IN_MINUS + j : IN_PLUS + (j - 3);
			comp[j] = (int) std::round(params[COMP_PARAM + j].getValue());
			G[j] = 0.0;
			ieq[j] = 0.0;
			v[j] = 0.0;
			if (!inputs[inputId].isConnected()) {
				capU[j] = 0.f;
				capI[j] = 0.f;
				continue;
			}
			v[j] = inputs[inputId].getVoltageSum();
			if (compIsCap(comp[j])) {
				G[j] = 2.0 * compC(comp[j]) / dt;	// trapezoidal companion conductance
				ieq[j] = G[j] * capU[j] + capI[j];
				if (realism.capLeak) {	// R9 = 10 MEG across the cap (Fig 6-4): parallel leak resistor
					double gl = 1.0 / 1e7;
					G[j] += gl;
					ieq[j] += gl * capU[j];
				}
			}
			else {
				G[j] = 1.0 / compR(comp[j]);
			}
			if (isMinus) {
				gall += G[j];
				if (fb[j]) { gf += G[j]; rhs -= ieq[j]; }
				else rhs += G[j] * v[j] - ieq[j];
			}
			else {
				pall += G[j];
				if (fb[j]) { pf += G[j]; prhs -= ieq[j]; }
				else prhs += G[j] * v[j] - ieq[j];
			}
		}

		// RepOp backplane mode applies ONLY when patched as an integrator (capacitive
		// feedback): on the hardware the mode logic drives the integrator cards' FET
		// switches, not the plain op-amp card. Resistive feedback / open loop always runs.
		bool isIntegrator = false;
		for (int j = 0; j < 5; j++)
			if (fb[j] && compIsCap(comp[j]))
				isIntegrator = true;
		int mode = isIntegrator ? busMode : 2;	// 2 = OPERATE
		if (realism.ampDrift && isIntegrator && mode == 2)	// residual amp bias/offset ~5 µA into the node
			rhs -= 5e-6;	// (0.1 µF feedback cap → ~50 V/s ramp, saturation in ~200 ms: APDX 1-12g)
		if (mode != lastMode) {
			if (mode == 0)	// RESET discharges the feedback caps
				for (int j = 0; j < 5; j++) { capU[j] = 0.f; capI[j] = 0.f; }
			lastMode = mode;
		}

		// vPlus = (prhs + pf*Vout)/pall  (pall==0: +input floats to REF = 0 V)
		// vMinus = (rhs + gf*Vout)/gall
		// Vout = A*(vPlus - vMinus) + offset
		double p0 = pall ? prhs / pall : 0.0, p1 = pall ? pf / pall : 0.0;
		double vout;
		if (mode == 1) {
			vout = heldVout;	// HOLD: freeze
		}
		else if (mode == 0) {
			vout = 0.0;	// RESET: caps discharged, node floats
		}
		else if (gall == 0.0) {
			vout = 0.0;	// nothing patched into -IN: node floats
		}
		else {
			// Vout = A·(vPlus - V-), V- = (rhs + gf·Vout)/gall  =>
			// Vout = A·(p0 - m0) / (1 - A·p1 + A·m1)   (offset NOT in here — see below)
			double m0 = rhs / gall, m1 = gf / gall;
			vout = A * (p0 - m0) / (1.0 - A * p1 + A * m1);
		}

		// Update capacitor companion states with the actual node voltage (OPERATE only)
		if (mode == 2)
			heldVout = (float) vout;
		if (mode == 2 && gall != 0.0) {
			double vminus = (rhs + gf * vout) / gall;
			for (int j = 0; j < 3; j++) {
				if (!inputs[IN_MINUS + j].isConnected() || !compIsCap(comp[j]))
					continue;
				double u = (fb[j] ? vout : v[j]) - vminus;	// cap voltage jack - node
				capU[j] = (float) u;
				capI[j] = (float) (G[j] * u - ieq[j]);	// current jack -> node
			}
		}
		if (mode == 2 && pall != 0.0) {
			double vplus = (prhs + pf * vout) / pall;
			for (int j = 3; j < 5; j++) {
				if (!inputs[IN_PLUS + (j - 3)].isConnected() || !compIsCap(comp[j]))
					continue;
				double u = (fb[j] ? vout : v[j]) - vplus;
				capU[j] = (float) u;
				capI[j] = (float) (G[j] * u - ieq[j]);
			}
		}

		// BALANCE trim applied AFTER the amp core (as documented): inside the closed-loop
		// solve it would be divided by the loop gain (~1e5) and the knob would do nothing.
		vout = math::clamp((float) (vout + offset), -RAIL, RAIL);

		outputs[OUT_OUTPUT].setVoltage((float) vout);
		outputs[OUT_OUTPUT].setChannels(1);
		bool overload = std::fabs(vout) > MU;

		float lightTime = lamp.process(args.sampleTime);
		if (lightTime >= 0.f) {
			lights[OVERLOAD_LIGHT].setBrightnessSmooth(overload, lightTime);
		}
	}
};


// Bottle-plug ports use the shared BottlePort from plugin.hpp.

struct OpAmpWidget : ModuleWidget {
	OpAmpWidget(OpAmp* module) {
		setModule(module);
		// Hand-made skin replicating the original card (res/OpAmp.svg, 150x380 px = 10 HP,
		// paths only). Supply jacks 3/4/8/9, REF 10 and GND are printed only — rails are
		// internal ±15 V and an unconnected input already reads exactly 0 V (= REF).
		setPanel(createPanel(asset::plugin(pluginInstance, "res/OpAmp.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with res/OpAmp.svg
		// (user artwork, 150x380 px = 10 HP). Supply jacks 3/4/8/9/10/12, GND 11 printed only.
		// BALANCE knob (SVG 77,302) + saturation lamp in the triangle (SVG 74,161)
		addParam(createParamCentered<RoundSmallBlackKnob>(mm2px(Vec(26.07f, 102.28f)), module, OpAmp::OFFSET_PARAM));
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(24.28f, 54.42f)), module, OpAmp::OVERLOAD_LIGHT)); // SVG 71.7,160.7 — lamp bezel centered in the triangle

		// -IN jacks 1, 2, 5 (SVG 39, 55/89/125) with component dot
		const float inMinusY[3] = {18.61f, 30.12f, 42.33f};
		for (int i = 0; i < 3; i++) {
			BottlePort* port = createInputCentered<BottlePort>(mm2px(Vec(13.21f, inMinusY[i])), module, OpAmp::IN_MINUS + i);
			port->module = module;
			port->paramId = OpAmp::COMP_PARAM + i;
			port->menuTitle = "Bottle plug (series component)";
			port->count = OpAmp::COMP_LEN;
			addInput(port);
		}

		// +IN jacks 7, 8 (SVG 39,196 / 39,231) — paralleled on the card, also with bottle-plug chooser
		const float inPlusY[2] = {66.38f, 78.22f};
		for (int i = 0; i < 2; i++) {
			BottlePort* port = createInputCentered<BottlePort>(mm2px(Vec(13.21f, inPlusY[i])), module, OpAmp::IN_PLUS + i);
			port->module = module;
			port->paramId = OpAmp::COMP_PARAM + 3 + i;
			port->menuTitle = "Bottle plug (series component)";
			port->count = OpAmp::COMP_LEN;
			addInput(port);
		}

		// OUT jack 6 (SVG 109,161)
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(36.91f, 54.54f)), module, OpAmp::OUT_OUTPUT));
	}

	void appendContextMenu(ui::Menu* menu) override {
		if (module)
			appendRealismMenu(menu, &((OpAmp*) module)->realism);
	}
};


Model* modelOpAmp = createModel<OpAmp, OpAmpWidget>("OpAmp");
