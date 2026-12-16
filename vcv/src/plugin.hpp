#pragma once
#include <rack.hpp>
#include <atomic>

using namespace rack;

extern Plugin* pluginInstance;

// ---- Hardware constants of the 6F13 (single source of truth) ----
static constexpr float HW_CLAMP_RAIL = 10.f;	// diode clamp rail: outputs "limited to approximately ±10 V"
static constexpr float HW_DIODE_VD = 0.6f;	// silicon diode forward voltage (soft knee)
static constexpr float HW_CLAMP_CEILING = 10.7f;	// hard ceiling = rail + max diode drop
static constexpr float HW_RAIL = 15.f;		// ±15 V supply rails (OpAmp, DiffAmp saturate here)
static constexpr float HW_ADC_LSB = 10.f / 256.f;	// A/D + D/A: 39.06 mV per count (Table 2-9)
static constexpr float METER_RANGES[5] = {0.15f, 0.5f, 1.5f, 5.f, 15.f};	// METER FUNCTION buttons

// Diode clamp shared by Summer and Summer/Integrator: linear up to the ±10 V rail,
// then a silicon-diode soft knee (log1p conduction), hard ceiling at ±10.7 V.
inline float diodeClamp(float x) {
	float a = std::fabs(x);
	float y = (a <= HW_CLAMP_RAIL) ? a : HW_CLAMP_RAIL + HW_DIODE_VD * std::log1p((a - HW_CLAMP_RAIL) / HW_DIODE_VD);
	return std::copysign(math::clamp(y, -HW_CLAMP_CEILING, HW_CLAMP_CEILING), x);
}

// Monospace font used by the meter readouts; loaded once, not per frame.
inline std::shared_ptr<window::Font> monoFont() {
	static std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
	return font;
}

// Internal "backplane" bus of the 6F13: on the real machine the rep-op section (07)
// is hard-wired to the integrators (08) and its logic clock to the A/D (11) — no front
// panel jacks. In VCV all modules live in this one plugin, so the bus is plugin-global
// state that RepOp writes and the consumers read (atomics: the engine may be multithreaded).
struct MachineBus {
	std::atomic<int> mode{2};			// rep-op mode bus: 0=RESET, 1=HOLD, 2=OPERATE (read by 08/11)
	std::atomic<unsigned> clockTick{0};	// increments on each logic-clock pulse (read by 11)
};
extern MachineBus g_bus;

// 10-turn knob (Spectrol 532 on the hardware): full param range spans 10 turns of the
// usual ~300 deg sweep, so 1 turn = range/10. The oversized angle range also makes Rack's
// drag 10x finer automatically (Knob::onDragMove scales by range/(maxAngle-minAngle));
// onChange below skips the usual fmod(angle, 2pi) so the pointer really winds through
// all 10 turns instead of folding into one.
// Small index-window readout (Spectrol counter window): draws its own frame and the
// param's value, e.g. "6.30" — with 1 turn = 1 V the integer part is the turn number.
struct ValueWindow : widget::Widget {
	engine::Module* module = NULL;
	int paramId = 0;
	void draw(const DrawArgs& args) override {
		nvgBeginPath(args.vg);
		nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
		nvgFillColor(args.vg, nvgRGBA(0xf4, 0xf3, 0xec, 0xff));
		nvgFill(args.vg);
		nvgStrokeColor(args.vg, nvgRGBA(0x6f, 0x6d, 0x66, 0xff));
		nvgStrokeWidth(args.vg, 0.7f);
		nvgStroke(args.vg);
		float v = module ? module->params[paramId].getValue() : 0.f;
		std::shared_ptr<window::Font> font = monoFont();
		if (font) {
			char buf[16];
			snprintf(buf, sizeof(buf), "%.2f", v);
			nvgFontFaceId(args.vg, font->handle);
			nvgFontSize(args.vg, 8.f);
			nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(args.vg, nvgRGBA(0x1c, 0x1a, 0x16, 0xff));
			nvgText(args.vg, box.size.x / 2, box.size.y / 2, buf, NULL);
		}
	}
};

// Center-zero needle gauge over a printed meter window (standalone Meter module):
// needle pivots at the bottom-center of the box, 0 at 12 o'clock, sweep +-60 deg —
// same as the RepOp meter gauge (full-scale range voltage = full deflection).
struct NeedleGauge : widget::Widget {
	const float* value = NULL;	// what the needle shows
	const float* range = NULL;	// full scale
	void draw(const DrawArgs& args) override {
		float v = value ? *value : 0.f;
		float r = range ? *range : 15.f;
		float t = math::clamp(v / r, -1.f, 1.f);
		float ang = -float(M_PI) / 2 + t * (float(M_PI) / 3);
		math::Vec p(box.size.x / 2, box.size.y - 2);	// pivot at bottom-center
		float len = box.size.y * 0.95f;
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, p.x, p.y);
		nvgLineTo(args.vg, p.x + len * std::cos(ang), p.y + len * std::sin(ang));
		nvgStrokeColor(args.vg, nvgRGBA(0xc8, 0x1d, 0x1d, 0xff));
		nvgStrokeWidth(args.vg, 1.6f);
		nvgStroke(args.vg);
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, p.x, p.y, 2.5f);
		nvgFillColor(args.vg, nvgRGBA(0x1c, 0x1a, 0x16, 0xff));
		nvgFill(args.vg);
		// numeric readout at the bottom of the window
		std::shared_ptr<window::Font> font = monoFont();
		if (font) {
			char buf[32];
			snprintf(buf, sizeof(buf), "%+.2f", v);
			nvgFontFaceId(args.vg, font->handle);
			nvgFontSize(args.vg, 9.f);
			nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(args.vg, nvgRGBA(0x1c, 0x1a, 0x16, 0xff));
			nvgText(args.vg, box.size.x / 2, box.size.y - 10.f, buf, NULL);
		}
	}
};

struct TenTurnKnob : RoundBlackKnob {
	TenTurnKnob() {
		minAngle = -0.83f * M_PI;
		maxAngle = minAngle + 10.f * 1.66f * M_PI;
	}
	void onChange(const ChangeEvent& e) override {
		float angle = 0.f;
		engine::ParamQuantity* pq = getParamQuantity();
		if (pq) {
			if (!pq->isBounded())
				angle = pq->getValue() * 2.f * M_PI;
			else if (pq->getRange() == 0.f)
				angle = (minAngle + maxAngle) / 2.f;
			else
				angle = math::rescale(pq->getValue(), pq->getMinValue(), pq->getMaxValue(), minAngle, maxAngle);
		}
		tw->identity();
		math::Vec center = sw->box.getCenter();
		tw->translate(center);
		tw->rotate(angle);
		tw->translate(center.neg());
		fb->setDirty();
		Knob::onChange(e);
	}
};

extern Model* modelRepOpSmall;
extern Model* modelClock;
extern Model* modelSummer;
extern Model* modelSummerIntegrator;
extern Model* modelDiffAmp;
extern Model* modelSelectorACDE;
extern Model* modelComparator;
extern Model* modelDAConverter;
extern Model* modelADConverter;
extern Model* modelOpAmp;
extern Model* modelFunctionGen;
extern Model* modelMeter;
extern Model* modelMultiplier;
extern Model* modelPotBankAC;
extern Model* modelPotBankDF;
extern Model* modelCommandPanel;

// Port widget matching the banana jacks printed on the panel artwork, so connected
// jacks look identical to the (widget-less) ground jacks. Shadow disabled (flat print look).
struct BananaPort : app::SvgPort {
	BananaPort() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/BananaPort.svg")));
		shadow->box.size = math::Vec();
	}
};

// ---- Shared bottle-plug chooser (modules 04, 08, 12) ----
// Canonical plug table of the 6F13 component bottles:
// 0=short(white) 1=10K(red) 2=100K(yellow) 3=0.01µF(black) 4=0.1µF(brown) 5=1µF(orange) 6=10µF(blue)
// (inline functions with local statics: C++11-safe, no out-of-line definitions needed)
inline const char* bottlePlugName(int c) {
	static const char* names[7] = {
		"Short (white)", "10K (red)", "100K (yellow)",
		"0.01 µF (black)", "0.1 µF (brown)", "1 µF (orange)", "10 µF (blue)"
	};
	return names[c];
}
inline const unsigned char* bottlePlugRGB(int c) {
	static const unsigned char rgb[7][3] = {
		{0xe8, 0xe6, 0xdc}, {0xb0, 0x30, 0x30}, {0xd8, 0xb0, 0x30},
		{0x1a, 0x1a, 0x18}, {0x7a, 0x4a, 0x2a}, {0xd8, 0x78, 0x30}, {0x30, 0x50, 0xb0}
	};
	return rgb[c];
}

// Tinted ring in the plug's color (shared by the port ring and the standalone dot).
inline void strokePlugRing(NVGcontext* vg, float cx, float cy, float r, float w, const unsigned char* rgb) {
	nvgBeginPath(vg);
	nvgCircle(vg, cx, cy, r);
	nvgStrokeColor(vg, nvgRGB(rgb[0], rgb[1], rgb[2]));
	nvgStrokeWidth(vg, w);
	nvgStroke(vg);
}

// Appends the bottle-plug check-menu. The module param `paramId` holds the LOCAL index
// (0..count-1, so saved patches keep their values); `map` optionally maps local index ->
// canonical plug index (nullptr = identity). `firstName` optionally overrides the label
// of local index 0 (e.g. module 08's "None (internal .001 µF)").
inline void appendBottleMenu(ui::Menu* menu, engine::Module* module, int paramId,
		const char* title, const int* map, int count, const char* firstName = nullptr, bool separator = true) {
	if (separator)
		menu->addChild(new ui::MenuSeparator);
	menu->addChild(createMenuLabel(title));
	for (int i = 0; i < count; i++) {
		int plug = map ? map[i] : i;
		const char* nm = (i == 0 && firstName) ? firstName : bottlePlugName(plug);
		ui::ColorDotMenuItem* mi = createCheckMenuItem<ui::ColorDotMenuItem>(nm, "",
			[module, paramId, i]() {
				return module && (int) std::round(module->params[paramId].getValue()) == i;
			},
			[module, paramId, i]() {
				if (module)
					module->params[paramId].setValue((float) i);
			});
		const unsigned char* rgb = bottlePlugRGB(plug);
		mi->color = nvgRGB(rgb[0], rgb[1], rgb[2]);
		menu->addChild(mi);
	}
}

// Banana port with a tinted ring + right-click bottle-plug menu (modules 04 and 08).
struct BottlePort : BananaPort {
	engine::Module* module = NULL;
	int paramId = 0;
	const char* menuTitle = "Bottle plug";
	const int* map = nullptr;	// local index -> canonical plug index
	int count = 7;
	const char* firstName = nullptr;
	void draw(const DrawArgs& args) override {
		BananaPort::draw(args);
		if (!module)
			return;
		int v = (int) std::round(module->params[paramId].getValue());
		const unsigned char* rgb = bottlePlugRGB(map ? map[v] : v);
		float s = box.size.x / 30.f;	// BananaPort.svg is 30x30 px, grey edge at r=12, white band r=6..12
		strokePlugRing(args.vg, 15.f * s, 15.f * s, 9.f * s, 5.5f * s, rgb);	// color the white band, leave the grey outer edge
	}
	void appendContextMenu(ui::Menu* menu) override {
		appendBottleMenu(menu, module, paramId, menuTitle, map, count, firstName);
	}
};

// Standalone jack dot (module 12): same tinted ring + menu, but as a plain widget
// (widget::Widget has no appendContextMenu, so the menu opens in onButton).
struct BottleDot : widget::Widget {
	engine::Module* module = NULL;
	int paramId = 0;
	const char* menuTitle = "Bottle plug";
	const int* map = nullptr;
	int count = 7;
	const char* firstName = nullptr;
	void draw(const DrawArgs& args) override {
		int v = module ? (int) std::round(module->params[paramId].getValue()) : 0;
		const unsigned char* rgb = bottlePlugRGB(map ? map[v] : v);
		float s = box.size.x / 22.f;	// jack art is r=11 in a 22px cell
		strokePlugRing(args.vg, box.size.x / 2, box.size.y / 2, 8.f * s, 5.f * s, rgb);
	}
	void onButton(const event::Button& e) override {
		if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_RIGHT)
			return;
		ui::Menu* menu = createMenu();
		appendBottleMenu(menu, module, paramId, menuTitle, map, count, firstName, false);
		e.consume(this);
	}
};

// ---- Hardware-realism toggles (right-click menu on the integrator modules 04/08) ----
// capLeak: capacitor leakage — on the real card R9 = 10 MEG sits across the feedback cap
// (Fig 6-4), discharging it (manual ¶3-15 "internal leakage"). Default ON (faithful).
// ampDrift: residual op-amp bias/offset current that BALANCE cannot null — ramps integrators
// toward saturation (appendix experiment 1-12). Modeled as ~5 µA into the summing node:
// with the 0.1 µF bottle in feedback (C≈0.101 µF) that's a ~50 V/s ramp → saturation in
// ~200 ms, exactly what 1-12g describes. Default OFF (keeps the verified baseline).
struct Realism {
	bool capLeak = true;
	bool ampDrift = false;
};
inline void appendRealismMenu(ui::Menu* menu, Realism* r) {
	menu->addChild(new ui::MenuSeparator);
	menu->addChild(createMenuLabel("Hardware realism"));
	menu->addChild(createCheckMenuItem("Capacitor leakage (10 MΩ across feedback cap)", "",
		[r]() { return r->capLeak; },
		[r]() { r->capLeak = !r->capLeak; }));
	menu->addChild(createCheckMenuItem("Amplifier drift (residual bias ~5 µA, ramps integrators)", "",
		[r]() { return r->ampDrift; },
		[r]() { r->ampDrift = !r->ampDrift; }));
}

// ---- Shared lamp refresh timer (all cards with an OVERLOAD/bit lamp) ----
// Wraps the ClockDivider(16) + lightTime boilerplate: call process() every sample;
// it returns lightTime (>0) when the lamp should refresh, -1 otherwise.
struct LampTimer {
	dsp::ClockDivider divider;
	LampTimer() {
		divider.setDivision(16);
	}
	float process(float sampleTime) {
		if (!divider.process())
			return -1.f;
		return sampleTime * divider.getDivision();
	}
};
