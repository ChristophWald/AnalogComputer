// Analog Computer "Compumedic" — POTENTIOMETER bank split into two 10 HP halves (the original
// 18 HP PotBank panel cut in half, lowest pot of each half replaced by the REFERENCE
// jack field): PotBankAC = pots A+B (left), PotBankDF = pots D+E (right). Panels:
// res/PotBankAC.svg / res/PotBankDF.svg (150x380 px = 10 HP each), cropped from
// res/PotBank.svg with the POTENTIOMETERS lettering centered on top; bottom of each
// panel carries the 6 REFERENCE jacks (+10V/0V/-10V paralleled pairs) lifted from
// res/ComponentSelector.svg.
// Behavior: per pot a buffered divider wiper = BOT + k*(TOP-BOT), TOP normalled +10 V,
// BOT normalled 0 V, latching/momentary output on/off pushbutton; REFERENCE jacks are
// fixed +10 V / 0 V / -10 V outputs.

#include "plugin.hpp"


struct PotBankHalf : Module {
	static constexpr int POTS = 2;
	char firstLetter;	// 'A' for the left half, 'D' for the right half

	enum ParamId {
		ENUMS(POT_PARAM, POTS), // + 0..1, coefficient in volts 0..10 (10-turn pot: 1 turn = 1 V)
		ENUMS(BUTTON_PARAM, POTS), // + 0..1, per-pot output on/off switch (latching, default ON)
		PARAMS_LEN
	};
	enum InputId {
		TOP_INPUT, // + 0..1, upper jack: one end of the element (normalled +10 V)
		BOT_INPUT = TOP_INPUT + POTS, // + 0..1, lower jack: other end (normalled 0 V)
		INPUTS_LEN = BOT_INPUT + POTS
	};
	enum OutputId {
		ENUMS(WIPER_OUTPUT, POTS),	// + 0..1, center jack: wiper
		ENUMS(REF_P10_OUTPUT, 2),	// REFERENCE +10V jacks (paralleled pair)
		ENUMS(REF_0_OUTPUT, 2),		// REFERENCE 0V (ground) jacks
		ENUMS(REF_M10_OUTPUT, 2),	// REFERENCE -10V jacks
		OUTPUTS_LEN
	};

	bool latching[POTS];	// per-pot switch mode: true = latching (default), false = momentary

	PotBankHalf(char first) : firstLetter(first) {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, 0);
		for (int i = 0; i < POTS; i++) {
			latching[i] = true;
			char name[64];
			snprintf(name, sizeof(name), "Pot %c coefficient (10-turn, 1 turn = 1 V)", firstLetter + i);
			configParam(POT_PARAM + i, 0.f, 10.f, 5.f, name, " V");
			snprintf(name, sizeof(name), "Pot %c output on/off", firstLetter + i);
			configSwitch(BUTTON_PARAM + i, 0.f, 1.f, 1.f, name, {"Off", "On"});
			snprintf(name, sizeof(name), "Pot %c top (upper jack)", firstLetter + i);
			configInput(TOP_INPUT + i, name);
			snprintf(name, sizeof(name), "Pot %c bottom (lower jack)", firstLetter + i);
			configInput(BOT_INPUT + i, name);
			snprintf(name, sizeof(name), "Pot %c wiper (center jack)", firstLetter + i);
			configOutput(WIPER_OUTPUT + i, name);
		}
		configOutput(REF_P10_OUTPUT + 0, "REFERENCE +10V jack 1");
		configOutput(REF_P10_OUTPUT + 1, "REFERENCE +10V jack 2 (paralleled)");
		configOutput(REF_0_OUTPUT + 0, "REFERENCE 0V jack 1");
		configOutput(REF_0_OUTPUT + 1, "REFERENCE 0V jack 2 (paralleled)");
		configOutput(REF_M10_OUTPUT + 0, "REFERENCE -10V jack 1");
		configOutput(REF_M10_OUTPUT + 1, "REFERENCE -10V jack 2 (paralleled)");
	}

	json_t* dataToJson() override {
		json_t* root = json_object();
		json_t* arr = json_array();
		for (int i = 0; i < POTS; i++)
			json_array_append_new(arr, json_boolean(latching[i]));
		json_object_set_new(root, "latching", arr);
		return root;
	}
	void dataFromJson(json_t* root) override {
		json_t* arr = json_object_get(root, "latching");
		if (arr && json_is_array(arr))
			for (int i = 0; i < POTS && i < (int) json_array_size(arr); i++)
				latching[i] = json_boolean_value(json_array_get(arr, i));
	}

	void process(const ProcessArgs& args) override {
		for (int i = 0; i < POTS; i++) {
			float top = inputs[TOP_INPUT + i].isConnected() ? inputs[TOP_INPUT + i].getVoltageSum() : 10.f;
			float bot = inputs[BOT_INPUT + i].isConnected() ? inputs[BOT_INPUT + i].getVoltageSum() : 0.f;
			float k = params[POT_PARAM + i].getValue() / 10.f;
			float wiper = bot + k * (top - bot);
			if (params[BUTTON_PARAM + i].getValue() < 0.5f)
				wiper = 0.f;
			outputs[WIPER_OUTPUT + i].setVoltage(wiper);
			outputs[WIPER_OUTPUT + i].setChannels(1);
		}
		for (int j = 0; j < 2; j++) {
			outputs[REF_P10_OUTPUT + j].setVoltage(10.f);
			outputs[REF_P10_OUTPUT + j].setChannels(1);
			outputs[REF_0_OUTPUT + j].setVoltage(0.f);
			outputs[REF_0_OUTPUT + j].setChannels(1);
			outputs[REF_M10_OUTPUT + j].setVoltage(-10.f);
			outputs[REF_M10_OUTPUT + j].setChannels(1);
		}
	}
};

struct PotBankAC : PotBankHalf { PotBankAC() : PotBankHalf('A') {} };
struct PotBankDF : PotBankHalf { PotBankDF() : PotBankHalf('D') {} };


// Pot dial: turnable dial art (res/NullPotDial.svg, 72x72 = the printed r=36 dials),
// same look and 10-turn behavior as the Meter module's DialKnob.
struct HalfDialKnob : TenTurnKnob {
	HalfDialKnob() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/NullPotDial.svg")));
	}
};

// Per-pot output on/off pushbutton with its own art (res/PotButton0/1.svg) instead of
// the standard VCV CKSS graphic. LATCHING by default; right-click menu switches to
// NON-LATCHING (momentary, rests OFF).
struct HalfPotButton : app::SvgSwitch {
	PotBankHalf* module = NULL;
	int pot = 0;
	HalfPotButton() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/PotButton0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/PotButton1.svg")));
	}
	void onButton(const event::Button& e) override {
		app::SvgSwitch::onButton(e);
		if (module && !module->latching[pot] && e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_RELEASE) {
			engine::ParamQuantity* pq = getParamQuantity();
			if (pq)
				pq->setValue(0.f);	// momentary: rest OFF
		}
	}
	void appendContextMenu(ui::Menu* menu) override {
		app::SvgSwitch::appendContextMenu(menu);
		if (!module)
			return;
		menu->addChild(createCheckMenuItem("Latching (default on)", "",
			[=]() { return module->latching[pot]; },
			[=]() {
				module->latching[pot] = !module->latching[pot];
				if (!module->latching[pot]) {
					engine::ParamQuantity* pq = getParamQuantity();
					if (pq)
						pq->setValue(0.f);
				}
			}));
	}
};

// LEFT = pots A-C (res/PotBankAC.svg), right = pots D-F (res/PotBankDF.svg, panel
// cropped 120 px to the left). All layout tables are SVG px of the ORIGINAL 270 px
// PotBank.svg; the right half subtracts 120 px on x.
template <bool LEFT>
struct PotBankHalfWidget : ModuleWidget {
	PotBankHalfWidget(PotBankHalf* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, LEFT ? "res/PotBankAC.svg" : "res/PotBankDF.svg")));

		const float sx = LEFT ? 0.f : -120.f;	// crop offset of the right half, SVG px
		static const float jackX = LEFT ? 16.7f : 255.7f;
		static const float topY[2]  = {LEFT ? 67.4f : 69.8f,  LEFT ? 171.4f : 174.5f};
		static const float midY[2]  = {LEFT ? 95.4f : 97.5f,  LEFT ? 200.2f : 201.2f};
		static const float botY[2]  = {LEFT ? 122.1f : 123.2f, LEFT ? 225.9f : 227.9f};
		static const float knobX[2] = {LEFT ? 92.4f : 178.6f, LEFT ? 91.3f : 178.6f};
		static const float knobY[2] = {LEFT ? 96.5f : 94.4f,  LEFT ? 201.2f : 202.2f};
		static const float winX[2]  = {LEFT ? 85.9f : 172.1f, LEFT ? 84.8f : 172.1f};
		static const float winY[2]  = {LEFT ? 64.0f : 61.9f,  LEFT ? 168.7f : 169.7f};
		static const float btnX[2]  = {LEFT ? 62.6f : 212.5f, LEFT ? 63.6f : 210.5f};
		static const float btnY[2]  = {45.1f, 149.9f};
		// REFERENCE jacks (bottom strip): +10V / 0V / -10V columns, two paralleled
		// jacks each — SVG px of the reorganized panels
		static const float refJ_AC[3][2][2] = {
			{{36.3f, 290.8f}, {34.8f, 317.4f}},	// +10V
			{{71.5f, 290.8f}, {71.5f, 316.6f}},	// 0V
			{{107.3f, 290.8f}, {107.3f, 317.4f}},	// -10V
		};
		static const float refJ_DF[3][2][2] = {
			{{41.8f, 286.3f}, {40.3f, 312.9f}},	// +10V
			{{77.0f, 286.3f}, {77.0f, 312.1f}},	// 0V
			{{112.8f, 286.3f}, {112.8f, 312.9f}},	// -10V
		};
		const float (*refJ)[2][2] = LEFT ? refJ_AC : refJ_DF;

		for (int i = 0; i < PotBankHalf::POTS; i++) {
			float x = (jackX + sx) / 2.952756f;
			addInput(createInputCentered<BananaPort>(mm2px(Vec(x, topY[i] / 2.952756f)), module, PotBankHalf::TOP_INPUT + i));
			addOutput(createOutputCentered<BananaPort>(mm2px(Vec(x, midY[i] / 2.952756f)), module, PotBankHalf::WIPER_OUTPUT + i));
			addInput(createInputCentered<BananaPort>(mm2px(Vec(x, botY[i] / 2.952756f)), module, PotBankHalf::BOT_INPUT + i));
			addParam(createParamCentered<HalfDialKnob>(mm2px(Vec((knobX[i] + sx) / 2.952756f, knobY[i] / 2.952756f)), module, PotBankHalf::POT_PARAM + i));
			HalfPotButton* b = createParamCentered<HalfPotButton>(mm2px(Vec((btnX[i] + sx) / 2.952756f, btnY[i] / 2.952756f)), module, PotBankHalf::BUTTON_PARAM + i);
			b->module = module;
			b->pot = i;
			addParam(b);
			// index window above the dial (art rect 13x8 px at winX/winY): live readout,
			// 20x10 window centered on it, same as PotBank/Meter
			ValueWindow* w = createWidget<ValueWindow>(mm2px(Vec((winX[i] + sx) - 3.5f, winY[i] - 1.f) / 2.952756f));
			w->box.size = mm2px(Vec(20, 10) / 2.952756f);
			w->module = module;
			w->paramId = PotBankHalf::POT_PARAM + i;
			addChild(w);
		}

		// REFERENCE jack pairs: +10V / 0V / -10V columns, two paralleled jacks each
		for (int v = 0; v < 3; v++)
			for (int j = 0; j < 2; j++)
				addOutput(createOutputCentered<BananaPort>(mm2px(Vec(refJ[v][j][0], refJ[v][j][1]) / 2.952756f), module, PotBankHalf::REF_P10_OUTPUT + v * 2 + j));
	}
};

using PotBankACWidget = PotBankHalfWidget<true>;
using PotBankDFWidget = PotBankHalfWidget<false>;

Model* modelPotBankAC = createModel<PotBankAC, PotBankACWidget>("PotBankAC");
Model* modelPotBankDF = createModel<PotBankDF, PotBankDFWidget>("PotBankDF");
