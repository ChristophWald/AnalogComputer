// Analog Computer "Compumedic" — COMPONENT SELECTOR on a 10 HP panel, two parallel groups (module 13)
// User panel art: docs/svg/ComponentSelector-10HP.svg (derived from module 12's 18 HP panel).
// Groups: A-C in parallel -> top IN/OUT pair; D-E in parallel -> second IN/OUT pair
// (the extra jack pair between the C and D rows). Behavior identical to module 12:
// pressed slots' bottle plugs sit in series IN->OUT (R parallel, C parallel + fixed caps),
// none pressed = open (0 V), assumed load R_LOAD = 100K, Tustin companion per sample.
// Fixed internal caps per Fig 6-1 as printed on this panel: A = 1 MFD, B = 10 MFD.
// Spec: docs/modules/13-selector-ac-de.md

#include "plugin.hpp"


struct SelectorACDE : Module {
	enum ParamId {
		ENUMS(BUTTON_PARAM, 5),	// A..E latching pushbuttons (1 = pressed/connected)
		ENUMS(COMP_PARAM, 5),	// bottle plug per slot (chosen via the pair's context menu)
		PARAMS_LEN
	};
	enum InputId {
		IN_ABC_INPUT,		// group A-C "OUTPUT" jack 1 (patch source here)
		IN_DE_INPUT,		// group D-E "OUTPUT" jack 1
		INPUTS_LEN
	};
	enum OutputId {
		OUT_ABC_OUTPUT,		// group A-C "OUTPUT" jack 2
		OUT_DE_OUTPUT,		// group D-E "OUTPUT" jack 2
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	// canonical bottle set (names/colors in plugin.hpp): 0=short 1=10K 2=100K 3=0.01µF 4=0.1µF 5=1µF 6=10µF
	enum Comp {
		COMP_SHORT,
		COMP_10K,
		COMP_100K,
		COMP_C001,
		COMP_C01,
		COMP_1U,
		COMP_10U,
		COMP_LEN
	};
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

	static constexpr double RLOAD = 100e3;	// assumed load at the receiving module input
	// fixed internal capacitors across the jack pairs (Fig 6-1, as printed on this panel): A = 1 MFD, B = 10 MFD
	static constexpr double FIXEDC[5] = {1e-6, 10e-6, 0.0, 0.0, 0.0};
	static const char SLOTNAME[5];	// "A".."E"
	// group membership: slots 0-2 (A-C) -> group 0, slots 3-4 (D-E) -> group 1
	static constexpr int SLOTGROUP[5] = {0, 0, 0, 1, 1};

	// per-group Tustin companion state of the series element (cap voltage u, cap current i)
	float capU[2] = {};
	float capI[2] = {};

	SelectorACDE() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int s = 0; s < 5; s++) {
			configSwitch(BUTTON_PARAM + s, 0.f, 1.f, 0.f, string::f("Slot %c pushbutton", SLOTNAME[s]));
			configParam(COMP_PARAM + s, 0.f, COMP_LEN - 1.f, COMP_SHORT, string::f("Bottle plug %c", SLOTNAME[s]));
		}
		configInput(IN_ABC_INPUT, "In (group A-C)");
		configInput(IN_DE_INPUT, "In (group D-E)");
		configOutput(OUT_ABC_OUTPUT, "Out (group A-C)");
		configOutput(OUT_DE_OUTPUT, "Out (group D-E)");
	}

	void process(const ProcessArgs& args) override {
		double dt = args.sampleTime;
		for (int g = 0; g < 2; g++) {
			double gR = 0.0, Ceq = 0.0;	// parallel conductance / total cap of pressed slots
			bool any = false;
			for (int s = 0; s < 5; s++) {
				if (SLOTGROUP[s] != g || params[BUTTON_PARAM + s].getValue() < 0.5f)
					continue;
				any = true;
				int c = (int) std::round(params[COMP_PARAM + s].getValue());
				if (compIsCap(c))
					Ceq += compC(c);
				else
					gR += 1.0 / compR(c);
				Ceq += FIXEDC[s];	// internal fixed cap always parallel
			}
			float vin = inputs[IN_ABC_INPUT + g].getVoltageSum();
			float vout;
			if (!any) {
				vout = 0.f;	// no pushbutton pressed: output open
				capU[g] = 0.f;
				capI[g] = 0.f;
			}
			else {
				double R = gR > 0.0 ? 1.0 / gR : 1e12;	// open if caps only
				double Gc = 2.0 * Ceq / dt;
				double G = 1.0 / R + Gc;			// companion conductance of series Z
				double ieq = Gc * capU[g] + capI[g];
				// Vin --[Z]-- Vout --[RLOAD]-- gnd:  i = G·(Vin-Vout) - ieq = Vout/RLOAD
				vout = (float) ((G * vin - ieq) / (G + 1.0 / RLOAD));
				double v = vin - vout;				// element voltage
				capU[g] = (float) v;
				capI[g] = (float) (Gc * v - ieq);		// cap current only
			}
			outputs[OUT_ABC_OUTPUT + g].setVoltage(vout);
			outputs[OUT_ABC_OUTPUT + g].setChannels(1);
		}
	}
};

const char SelectorACDE::SLOTNAME[5] = {'A', 'B', 'C', 'D', 'E'};
constexpr double SelectorACDE::FIXEDC[5];
constexpr int SelectorACDE::SLOTGROUP[5];

// Ganged slot pushbuttons with the shared selector-button art (res/SelButton*.svg).
struct SelRowButton : app::SvgSwitch {
	SelRowButton() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SelButton0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SelButton1.svg")));
	}
};


struct SelectorACDEWidget : ModuleWidget {
	SelectorACDEWidget(SelectorACDE* module) {
		setModule(module);
		// User panel art docs/svg/ComponentSelector-10HP.svg (150x380 px = 10 HP), copied to res/.
		setPanel(createPanel(asset::plugin(pluginInstance, "res/SelectorACDE.svg")));

		// Widget positions in mm = SVG px / 2.952756 — synced with res/SelectorACDE.svg.
		// Group A-C IN/OUT pair: SVG (93.53,63.95) / (129.63,63.95)
		addInput(createInputCentered<BananaPort>(mm2px(Vec(93.53f, 63.95f) / 2.952756f), module, SelectorACDE::IN_ABC_INPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(129.63f, 63.95f) / 2.952756f), module, SelectorACDE::OUT_ABC_OUTPUT));
		// Group D-E IN/OUT pair (between the C and D rows): SVG (93.06,228.32) / (128.96,228.32)
		addInput(createInputCentered<BananaPort>(mm2px(Vec(93.06f, 228.32f) / 2.952756f), module, SelectorACDE::IN_DE_INPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(128.96f, 228.32f) / 2.952756f), module, SelectorACDE::OUT_DE_OUTPUT));

		// slot rows 0..4 = A,B,C,D,E: jack-pair dots + pushbutton (px coords from the panel art)
		const float dotX1[5] = {92.93f, 92.93f, 92.93f, 92.81f, 93.06f};
		const float dotX2[5] = {129.63f, 128.43f, 128.43f, 128.71f, 128.96f};
		const float dotY[5]  = {98.25f, 142.15f, 186.55f, 260.34f, 303.57f};
		const float btnX[5]  = {43.13f, 42.83f, 41.93f, 42.71f, 42.96f};
		const float btnY[5]  = {97.75f, 142.15f, 186.55f, 259.74f, 302.97f};
		static char dotTitles[5][24];	// persistent menu titles, one per slot A-E
		for (int s = 0; s < 5; s++)
			snprintf(dotTitles[s], sizeof(dotTitles[s]), "Bottle plug %c (jack pair)", SelectorACDE::SLOTNAME[s]);
		for (int r = 0; r < 5; r++) {
			BottleDot* d1 = createWidget<BottleDot>(mm2px(Vec(dotX1[r], dotY[r]) / 2.952756f));
			d1->box.size = mm2px(Vec(22, 22) / 2.952756f);
			d1->box.pos = d1->box.pos.minus(d1->box.size.div(2));	// createWidget anchors top-left — re-center on the jack
			d1->module = module;
			d1->paramId = SelectorACDE::COMP_PARAM + r;
			d1->menuTitle = dotTitles[r];
			d1->count = SelectorACDE::COMP_LEN;
			addChild(d1);
			BottleDot* d2 = createWidget<BottleDot>(mm2px(Vec(dotX2[r], dotY[r]) / 2.952756f));
			d2->box.size = mm2px(Vec(22, 22) / 2.952756f);
			d2->box.pos = d2->box.pos.minus(d2->box.size.div(2));
			d2->module = module;
			d2->paramId = SelectorACDE::COMP_PARAM + r;
			d2->menuTitle = dotTitles[r];
			d2->count = SelectorACDE::COMP_LEN;
			addChild(d2);
			addParam(createParamCentered<SelRowButton>(mm2px(Vec(btnX[r], btnY[r]) / 2.952756f), module, SelectorACDE::BUTTON_PARAM + r));
		}
	}
};


Model* modelSelectorACDE = createModel<SelectorACDE, SelectorACDEWidget>("SelectorACDE");
