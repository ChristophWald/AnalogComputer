// Analog Computer "Compumedic" — DIFFERENTIAL AMPLIFIER card (module 09)
// Spec: docs/modules/09-diff-amp.md; manual Table 2-7, ¶1-17, ¶3-24/3-25;
//       schematic Fig 6-9 (dwg 1441299, front panel + PC board) + parts list 1441335.
//
// Hardware (schematic): Q1 MC1439G op-amp on ±15 V rails.
//   Front panel ladders (1% resistors, sheet 2 of 2):
//     inverting jacks:  J1 20K, J2 10K, J3 4.99K, J6 3.01K, J5 1K, J4 direct
//     non-inverting:    J14 20K, J16 10K, J17 4.99K, J13 3.01K, J12 1K, J11 direct
//   PC board: R1=R2 1K 1% in series from each panel rail to the -/+ pins;
//     R3 100K 1% (+C1 10pF) from + pin to AGND; feedback R4 100K 1% ∥ C2 10pF
//     (pole ~159 kHz — the "bandwidth limiting"; C3 2200pF ∥ R5 10K is compensation
//     to pin 1, output R8 1K + C6 10pF ~16 MHz — all far above audio, not modeled).
//   NO clamp diodes, NO saturation lamp on this card (parts list has none, photo shows
//   none): output saturates hard at the ±15 V rails, like module 04.
//   J7/J8 paralleled outputs, J9/J10 ground jacks printed only.
//
// VCV model: per-sample nodal solve with finite open-loop gain A=1e5 and a Tustin
// companion for the feedback cap C2 (same convention as OpAmp.cpp):
//   + node:  V+ = Σ gp·V+in / (Σ gp + 1/R3)          (no feedback reaches it)
//   - node:  V- = (rhs - ieq + gf·Vout) / G,  gf = 1/R4 + 2·C2/dt
//   Vout = A·(V+ - V-), solved self-consistently, clamped to ±15 V.
// Per-jack - gain = 100K/(1K+Rjack): J4 x100, J5 x50, J6 x24.9, J3 x16.7, J2 x9.1, J1 x4.8.
// With both sides patched: Vout ≈ 100·(V+ - V-); + only, nothing on -: follower (real).

#include "plugin.hpp"


struct DiffAmp : Module {
	enum ParamId {
		PARAMS_LEN
	};
	enum InputId {
		ENUMS(IN_MINUS, 6),	// panel jacks J1,J2,J3,J4,J5,J6 (inverting)
		ENUMS(IN_PLUS, 6),	// panel jacks J11,J12,J13,J14,J16,J17 (non-inverting)
		INPUTS_LEN
	};
	enum OutputId {
		OUT_7_OUTPUT,		// panel jack J7
		OUT_8_OUTPUT,		// panel jack J8 (paralleled)
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN		// no saturation lamp on this card
	};

	static constexpr double RBOARD = 1e3;	// R1=R2 1K 1% series to the pins
	static constexpr double R3 = 100e3;	// + pin to AGND
	static constexpr double R4 = 100e3;	// feedback resistor
	static constexpr double C2 = 10e-12;	// feedback cap (159 kHz pole)
	static constexpr double A = 1e5;	// open-loop gain
	static constexpr float RAIL = HW_RAIL;	// ±15 V rails, hard saturation, no clamp diodes

	static const int MJACK[6];	// panel jack numbers, - side: 1,2,3,4,5,6
	static const int PJACK[6];	// + side: 11,12,13,14,16,17
	static constexpr double RMINUS[6] = {20e3, 10e3, 4.99e3, 0.0, 1e3, 3.01e3};
	static constexpr double RPLUS[6]  = {0.0, 1e3, 3.01e3, 20e3, 10e3, 4.99e3};

	// Tustin companion state for the feedback cap C2 (capU = vout - vminus, capI = current out->node)
	float capU = 0.f, capI = 0.f;

	DiffAmp() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int i = 0; i < 6; i++)
			configInput(IN_MINUS + i, string::f("In - J%d (%s)", MJACK[i], RMINUS[i] > 0 ? "resistor ladder" : "direct"));
		for (int i = 0; i < 6; i++)
			configInput(IN_PLUS + i, string::f("In + J%d (%s)", PJACK[i], RPLUS[i] > 0 ? "resistor ladder" : "direct"));
		configOutput(OUT_7_OUTPUT, "Out J7");
		configOutput(OUT_8_OUTPUT, "Out J8");
	}

	void process(const ProcessArgs& args) override {
		double dt = args.sampleTime;

		// + node: V+ = Σ gp·Vin / (Σ gp + g3) — only PATCHED jacks conduct (unpatched = open)
		double gp = 0.0, rhsp = 0.0;
		for (int j = 0; j < 6; j++) {
			if (!inputs[IN_PLUS + j].isConnected())
				continue;
			double g = 1.0 / (RBOARD + RPLUS[j]);
			gp += g;
			rhsp += g * inputs[IN_PLUS + j].getVoltageSum();
		}
		double g3 = 1.0 / R3;
		double vp = rhsp / (gp + g3);

		// - node: feedback R4 ∥ C2 as Norton companion (gf = 1/R4 + 2C2/dt, ieq = Gc·capU + capI)
		double Gc = 2.0 * C2 / dt;
		double ieq = Gc * capU + capI;
		double gf = 1.0 / R4 + Gc;
		double G = gf, rhsm = 0.0;
		for (int j = 0; j < 6; j++) {
			if (!inputs[IN_MINUS + j].isConnected())
				continue;
			double g = 1.0 / (RBOARD + RMINUS[j]);
			G += g;
			rhsm += g * inputs[IN_MINUS + j].getVoltageSum();
		}
		// Vout = A·(vp - V-), V- = (rhsm - ieq + gf·Vout)/G  =>
		// Vout = A·(vp·G - rhsm + ieq) / (G + A·gf)
		double vout = A * (vp * G - rhsm + ieq) / (G + A * gf);
		vout = math::clamp((float) vout, -RAIL, RAIL);

		// update cap companion state with the actual node voltage
		double vminus = (rhsm - ieq + gf * vout) / G;
		capU = (float) (vout - vminus);
		capI = (float) (Gc * capU - ieq);

		outputs[OUT_7_OUTPUT].setVoltage((float) vout);
		outputs[OUT_7_OUTPUT].setChannels(1);
		outputs[OUT_8_OUTPUT].setVoltage((float) vout);
		outputs[OUT_8_OUTPUT].setChannels(1);
	}
};

const int DiffAmp::MJACK[6] = {1, 2, 3, 4, 5, 6};
const int DiffAmp::PJACK[6] = {11, 12, 13, 14, 16, 17};
constexpr double DiffAmp::RMINUS[6];
constexpr double DiffAmp::RPLUS[6];


struct DiffAmpWidget : ModuleWidget {
	DiffAmpWidget(DiffAmp* module) {
		setModule(module);
		// Draft skin from the card photo (res/DiffAmp.svg, 150x380 px = 10 HP); replace with
		// user artwork from svg/ when available. Ground jacks J9/J10 printed only, no ports.
		setPanel(createPanel(asset::plugin(pluginInstance, "res/DiffAmp.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with svg/DiffAmp.svg (user art)
		// - inputs J1,J2,J3,J4,J5,J6 (SVG 38,52 / 73,51 / 108,51 / 38,86 / 73,86 / 109,86)
		const float minusPos[6][2] = {{38, 52}, {73, 51}, {108, 51}, {38, 86}, {73, 86}, {109, 86}};
		for (int j = 0; j < 6; j++)
			addInput(createInputCentered<BananaPort>(mm2px(Vec(minusPos[j][0], minusPos[j][1]) / 2.952756f), module, DiffAmp::IN_MINUS + j));
		// + inputs J11,J12,J13,J14,J16,J17 (SVG 38,262 / 72.5,262.5 / 107.5,262.5 / 37.5,297.5 / 72.5,297.5 / 108,297.5)
		const float plusPos[6][2] = {{38, 262}, {72.5f, 262.5f}, {107.5f, 262.5f}, {37.5f, 297.5f}, {72.5f, 297.5f}, {108, 297.5f}};
		for (int j = 0; j < 6; j++)
			addInput(createInputCentered<BananaPort>(mm2px(Vec(plusPos[j][0], plusPos[j][1]) / 2.952756f), module, DiffAmp::IN_PLUS + j));
		// outputs J7, J8 (SVG 74,122 / 108,122)
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(74, 122) / 2.952756f), module, DiffAmp::OUT_7_OUTPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(108, 122) / 2.952756f), module, DiffAmp::OUT_8_OUTPUT));
	}
};


Model* modelDiffAmp = createModel<DiffAmp, DiffAmpWidget>("DiffAmp");
