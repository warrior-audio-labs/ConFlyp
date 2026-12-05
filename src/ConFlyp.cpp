#include "plugin.hpp"
#include <osdialog.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static constexpr int kContexts = 16;
static constexpr int kMappingsPerContext = 4;
static constexpr int kControllers = 4;
static constexpr int kSlotsPerMapping = 92;

enum MessageType {
	MSG_CC = 0,
	MSG_NOTE = 1,
	MSG_PITCH_BEND = 2,
	MSG_PROGRAM_CHANGE = 3,
	MSG_TYPE_LEN = 4
};

struct MidiBinding {
	int controllerIndex = 0; // 0-3
	std::string deviceName;
	int driverId = -1;
	int deviceId = -1;
	int channel = 0; // 0 omni
	int type = MSG_CC;
	int number = 0;
};

struct ControlAssignment {
	bool enabled = true;
	bool hasTarget = false;
	int64_t targetModuleId = -1;
	int targetParamId = -1;
	std::string targetModuleName;
	std::string targetParamName;
	MidiBinding midi;
	float minValue = 0.f;
	float maxValue = 1.f;
	float slewMs = 0.f;
};

struct MappingSet {
	std::string name;
	std::array<ControlAssignment, kSlotsPerMapping> slots{};
};

struct ContextDef {
	std::string name;
	bool enabled = true;
	std::array<MappingSet, kMappingsPerContext> mappings{};
	bool hasSwitchTrigger = false;
	MidiBinding switchTrigger;
};

struct ConFlyp : Module {
	enum ParamId {
		MODE_PARAM,            // 0=Edit,1=Live
		CONTEXT_PARAM,
		ACTIVE_CONTEXT_PARAM,
		MAPPING_PARAM,
		ACTIVE_MAPPING_PARAM,
		STATUS_PARAM,
		ASSIGN_PARAM,
		CONFIRM_PARAM,
		CANCEL_PARAM,
		PARAMS_LEN
	};
	enum InputId { INPUTS_LEN };
	enum OutputId { OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	std::array<ContextDef, kContexts> contexts{};
	std::array<midi::InputQueue, kControllers> controllerInputs{};
	MappingSet clipboardMapping;
	bool hasClipboardMapping = false;
	ContextDef clipboardContext;
	bool hasClipboardContext = false;
	int64_t argsFrame = 0;
	std::string statusText = "Idle";
	bool statusDirty = true;

	enum AssignState { ASSIGN_IDLE, ASSIGN_TARGET, ASSIGN_MIDI };
	AssignState assignState = ASSIGN_IDLE;
	struct Staged { int slot = -1; ControlAssignment a; };
	std::vector<Staged> staged;
	int assignNextSlot = 0;
	int assignCurrentSlot = -1;
	ControlAssignment assignPending;
	int64_t lastTouchedModuleId = -1;
	int lastTouchedParamId = -1;

	enum LearnMode { LEARN_NONE, LEARN_CTX_SWITCH, LEARN_NEXT_CTX, LEARN_PREV_CTX, LEARN_MAP_NEXT, LEARN_MAP_PREV, LEARN_MAP_ENCODER };
	LearnMode learnMode = LEARN_NONE;
	bool hasNextCtx=false, hasPrevCtx=false, hasMapNext=false, hasMapPrev=false, hasMapEncoder=false;
	MidiBinding nextCtxTrig, prevCtxTrig, mapNextTrig, mapPrevTrig, mapEncoderTrig;

	dsp::SchmittTrigger assignTrig, confirmTrig, cancelTrig;

	struct ContextParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override { return string::f("Context %d", (int)std::round(getValue()) + 1); }
	};
	struct MappingParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override { return string::f("Mapping %d", (int)std::round(getValue()) + 1); }
	};
	struct ActiveContextParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override { return string::f("Active context %d", (int)std::round(getValue()) + 1); }
	};
	struct ActiveMappingParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override { return string::f("Active mapping %d", (int)std::round(getValue()) + 1); }
	};
	struct StatusParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override { auto* m=dynamic_cast<ConFlyp*>(module); return m?m->statusText:"Idle"; }
	};

	ConFlyp() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(MODE_PARAM, 0.f, 1.f, 0.f, "Mode", {"Edit", "Live play"});
		configParam<ContextParamQuantity>(CONTEXT_PARAM, 0.f, kContexts - 1, 0.f, "Context");
		paramQuantities[CONTEXT_PARAM]->snapEnabled = true;
		configParam<ActiveContextParamQuantity>(ACTIVE_CONTEXT_PARAM, 0.f, kContexts - 1, 0.f, "Active context");
		paramQuantities[ACTIVE_CONTEXT_PARAM]->snapEnabled = true;
		configParam<MappingParamQuantity>(MAPPING_PARAM, 0.f, kMappingsPerContext - 1, 0.f, "Mapping");
		paramQuantities[MAPPING_PARAM]->snapEnabled = true;
		configParam<ActiveMappingParamQuantity>(ACTIVE_MAPPING_PARAM, 0.f, kMappingsPerContext - 1, 0.f, "Active mapping");
		paramQuantities[ACTIVE_MAPPING_PARAM]->snapEnabled = true;
		configParam<StatusParamQuantity>(STATUS_PARAM, 0.f, 31.f, 0.f, "Status");
		paramQuantities[STATUS_PARAM]->snapEnabled = true;
		configButton(ASSIGN_PARAM, "Assign controls");
		configButton(CONFIRM_PARAM, "Confirm assignments");
		configButton(CANCEL_PARAM, "Cancel assignments");

		for (int c = 0; c < kContexts; c++) {
			contexts[c].name = string::f("Context %d", c + 1);
			for (int m = 0; m < kMappingsPerContext; m++)
				contexts[c].mappings[m].name = string::f("Mapping %d", m + 1);
		}
	}

	int selectedContext() { return clamp((int)std::round(params[CONTEXT_PARAM].getValue()), 0, kContexts-1); }
	int activeContext() { return clamp((int)std::round(params[ACTIVE_CONTEXT_PARAM].getValue()), 0, kContexts-1); }
	int selectedMapping() { return clamp((int)std::round(params[MAPPING_PARAM].getValue()), 0, kMappingsPerContext-1); }
	int activeMapping() { return clamp((int)std::round(params[ACTIVE_MAPPING_PARAM].getValue()), 0, kMappingsPerContext-1); }
	bool isEditMode() { return params[MODE_PARAM].getValue() < 0.5f; }

	void setStatus(const std::string& s) {
		if (statusText == s) return;
		statusText = s;
		float v = params[STATUS_PARAM].getValue(); v += 1.f; if (v > 31.f) v = 0.f;
		params[STATUS_PARAM].setValue(v);
	}

	int findNextFreeSlot(const MappingSet& ms, int start) const {
		for (int i = 0; i < kSlotsPerMapping; i++) {
			int idx = (start + i) % kSlotsPerMapping;
			if (!ms.slots[idx].hasTarget) return idx;
		}
		return -1;
	}

	std::string controllerDeviceName(int i) {
		if (i < 0 || i >= kControllers) return "";
		return controllerInputs[i].getDeviceName(controllerInputs[i].deviceId);
	}

	bool controllerIsSet(int i) {
		return i >= 0 && i < kControllers && controllerInputs[i].deviceId >= 0;
	}

	int defaultControllerIndex() {
		// If only one controller is set up/present, default to it.
		int found = -1;
		for (int i = 0; i < kControllers; i++) {
			if (controllerIsSet(i)) {
				if (found != -1) return 0; // multiple set: no single default, but controller 1 is first
				found = i;
			}
		}
		return found >= 0 ? found : 0;
	}

	int detectControllerIndexForMessage(const midi::Message& msg, int sourceIndex) {
		// sourceIndex is which input queue produced it.
		if (sourceIndex >= 0 && sourceIndex < kControllers) return sourceIndex;
		return defaultControllerIndex();
	}

	bool bindingMatches(const MidiBinding& b, const midi::Message& msg, int sourceIndex, bool triggerOnly = false) {
		if (b.controllerIndex != sourceIndex) {
			// Different controller input; ignore.
			return false;
		}
		int ch = (int)msg.getChannel() + 1;
		if (b.channel != 0 && b.channel != ch) return false;
		uint8_t st = msg.getStatus();
		switch (b.type) {
			case MSG_CC:
				return st == 0xb && (int)msg.getNote() == b.number;
			case MSG_NOTE:
				if ((int)msg.getNote() != b.number) return false;
				if (st == 0x9 && msg.getValue() > 0) return true;
				if (st == 0x8) return !triggerOnly; // note off = value 0 for mappings
				if (st == 0x9 && msg.getValue() == 0) return !triggerOnly;
				return false;
			case MSG_PITCH_BEND:
				return st == 0xe;
			case MSG_PROGRAM_CHANGE:
				return st == 0xc && (int)msg.getNote() == b.number;
			default:
				return false;
		}
	}

	int midiValue(const MidiBinding& b, const midi::Message& msg) const {
		uint8_t st = msg.getStatus();
		if (b.type == MSG_CC && st == 0xb) return msg.getValue();
		if (b.type == MSG_NOTE) {
			if (st == 0x9) return msg.getValue(); // 0-127
			if (st == 0x8) return 0;
		}
		if (b.type == MSG_PITCH_BEND && st == 0xe) return ((int)msg.getValue() << 7 | (int)msg.getNote()) - 8192;
		if (b.type == MSG_PROGRAM_CHANGE && st == 0xc) return 127;
		return 0;
	}

	float normalize(const ControlAssignment& a, int value) const {
		float n = 0.f;
		if (a.midi.type == MSG_PITCH_BEND) n = clamp(((float)value + 8192.f) / 16383.f, 0.f, 1.f);
		else n = clamp((float)value / 127.f, 0.f, 1.f);
		// Control-agnostic: source value maps linearly to target range.
		// This allows buttons->sliders, continuous->buttons, etc.
		return a.minValue + n * (a.maxValue - a.minValue);
	}

	void applyAssignment(const ControlAssignment& a, int value) {
		if (!a.hasTarget || a.targetModuleId < 0 || !APP) return;
		Module* target = APP->engine->getModule(a.targetModuleId);
		if (!target) return;
		if (a.targetParamId < 0 || a.targetParamId >= (int)target->params.size()) return;
		ParamQuantity* pq = target->paramQuantities[a.targetParamId];
		if (!pq) return;
		float t = normalize(a, value);
		float scaled = pq->getMinValue() + t * (pq->getMaxValue() - pq->getMinValue());
		pq->setValue(clamp(scaled, pq->getMinValue(), pq->getMaxValue()));
	}

	void setActiveContext(int idx) {
		idx = clamp(idx, 0, kContexts - 1);
		params[ACTIVE_CONTEXT_PARAM].setValue((float)idx);
		setStatus(string::f("Active context: %d - %s", idx + 1, contexts[idx].name.c_str()));
	}
	void nextContext() { setActiveContext((activeContext() + 1) % kContexts); }
	void prevContext() { setActiveContext((activeContext() + kContexts - 1) % kContexts); }

	void moveMapping(int delta) {
		if (isEditMode()) {
			int m = (selectedMapping() + delta + kMappingsPerContext) % kMappingsPerContext;
			params[MAPPING_PARAM].setValue((float)m);
			setStatus(string::f("Selected mapping %d (edit).", m + 1));
		} else {
			int m = (activeMapping() + delta + kMappingsPerContext) % kMappingsPerContext;
			params[ACTIVE_MAPPING_PARAM].setValue((float)m);
			setStatus(string::f("Active mapping %d (live).", m + 1));
		}
	}
	void selectMappingAbsolute(int m) {
		m = clamp(m, 0, kMappingsPerContext - 1);
		if (isEditMode()) { params[MAPPING_PARAM].setValue((float)m); setStatus(string::f("Selected mapping %d (edit).", m + 1)); }
		else { params[ACTIVE_MAPPING_PARAM].setValue((float)m); setStatus(string::f("Active mapping %d (live).", m + 1)); }
	}

	void startAssign() {
		if (!isEditMode()) { setStatus("Switch to Edit mode to assign controls."); return; }
		if (assignState != ASSIGN_IDLE) { setStatus("Assignment already active. Confirm or cancel first."); return; }
		staged.clear();
		MappingSet& ms = contexts[selectedContext()].mappings[selectedMapping()];
		assignNextSlot = findNextFreeSlot(ms, 0);
		if (assignNextSlot < 0) { setStatus("No free slots in this mapping."); return; }
		assignCurrentSlot = -1;
		assignPending = ControlAssignment();
		assignState = ASSIGN_TARGET;
		lastTouchedModuleId = -1; lastTouchedParamId = -1;
		setStatus(string::f("Assign: touch target for slot %d.", assignNextSlot + 1));
	}

	void cancelAssign() {
		int n = (int)staged.size();
		staged.clear();
		assignState = ASSIGN_IDLE;
		assignCurrentSlot = -1;
		setStatus(n > 0 ? string::f("Assignments canceled (%d staged).", n) : "Assignments canceled.");
	}

	void confirmAssign() {
		if (staged.empty()) { setStatus("No staged assignments to confirm."); return; }
		MappingSet& ms = contexts[selectedContext()].mappings[selectedMapping()];
		for (auto& s : staged) {
			if (s.slot >= 0 && s.slot < kSlotsPerMapping) ms.slots[s.slot] = s.a;
		}
		int n = (int)staged.size();
		staged.clear();
		assignState = ASSIGN_IDLE;
		assignCurrentSlot = -1;
		setStatus(string::f("Saved %d assignment%s to Context %d Mapping %d.", n, n==1?"":"s", selectedContext()+1, selectedMapping()+1));
	}

	void captureTarget(Module* targetModule, int paramId) {
		if (assignState != ASSIGN_TARGET || !targetModule) return;
		if (targetModule == this) return;
		if (paramId < 0 || paramId >= (int)targetModule->params.size()) return;
		assignCurrentSlot = assignNextSlot;
		assignPending = ControlAssignment();
		assignPending.enabled = true;
		assignPending.hasTarget = true;
		assignPending.targetModuleId = targetModule->id;
		assignPending.targetParamId = paramId;
		assignPending.targetModuleName = targetModule->model ? targetModule->model->name : "Module";
		assignPending.targetParamName = targetModule->paramQuantities[paramId] ? targetModule->paramQuantities[paramId]->name : string::f("Param %d", paramId + 1);
		lastTouchedModuleId = targetModule->id;
		lastTouchedParamId = paramId;
		assignState = ASSIGN_MIDI;
		setStatus(string::f("Slot %d target captured. Move MIDI control.", assignCurrentSlot + 1));
	}

	bool isSupportedLearnMessage(const midi::Message& msg) const {
		uint8_t st = msg.getStatus();
		return st == 0xb || (st == 0x9 && msg.getValue() > 0) || st == 0xe || st == 0xc;
	}

	MidiBinding bindingFromMessage(const midi::Message& msg, int sourceIndex) {
		MidiBinding b;
		b.controllerIndex = sourceIndex;
		b.deviceName = controllerDeviceName(sourceIndex);
		b.driverId = controllerInputs[sourceIndex].driverId;
		b.deviceId = controllerInputs[sourceIndex].deviceId;
		b.channel = (int)msg.getChannel() + 1;
		uint8_t st = msg.getStatus();
		if (st == 0xb) { b.type = MSG_CC; b.number = msg.getNote(); }
		else if (st == 0x9) { b.type = MSG_NOTE; b.number = msg.getNote(); }
		else if (st == 0xe) { b.type = MSG_PITCH_BEND; b.number = 0; }
		else if (st == 0xc) { b.type = MSG_PROGRAM_CHANGE; b.number = msg.getNote(); }
		return b;
	}

	void stageMidi(const midi::Message& msg, int sourceIndex) {
		if (assignState != ASSIGN_MIDI) return;
		if (!isSupportedLearnMessage(msg)) return;
		assignPending.midi = bindingFromMessage(msg, sourceIndex);
		Staged s; s.slot = assignCurrentSlot; s.a = assignPending;
		staged.push_back(s);

		MappingSet& ms = contexts[selectedContext()].mappings[selectedMapping()];
		// find next free slot not used by staged either
		int next = -1;
		for (int i = 0; i < kSlotsPerMapping; i++) {
			int idx = (assignCurrentSlot + 1 + i) % kSlotsPerMapping;
			if (ms.slots[idx].hasTarget) continue;
			bool used = false;
			for (auto& stg : staged) if (stg.slot == idx) { used = true; break; }
			if (used) continue;
			next = idx; break;
		}
		if (next < 0) {
			assignState = ASSIGN_IDLE;
			assignCurrentSlot = -1;
			setStatus(string::f("Staged %d assignment%s. No free slots left. Confirm assignments.", (int)staged.size(), staged.size()==1?"":"s"));
			return;
		}
		assignNextSlot = next;
		assignCurrentSlot = -1;
		assignPending = ControlAssignment();
		assignState = ASSIGN_TARGET;
		lastTouchedModuleId = -1; lastTouchedParamId = -1;
		setStatus(string::f("Staged slot %d. Touch target for slot %d.", s.slot + 1, assignNextSlot + 1));
	}

	void processLearnMode(const midi::Message& msg, int sourceIndex) {
		if (!isSupportedLearnMessage(msg)) return;
		MidiBinding b = bindingFromMessage(msg, sourceIndex);
		switch (learnMode) {
			case LEARN_CTX_SWITCH:
				contexts[selectedContext()].switchTrigger = b;
				contexts[selectedContext()].hasSwitchTrigger = true;
				setStatus(string::f("Context switch learned for %s.", contexts[selectedContext()].name.c_str()));
				break;
			case LEARN_NEXT_CTX: nextCtxTrig = b; hasNextCtx = true; setStatus("Next context trigger learned."); break;
			case LEARN_PREV_CTX: prevCtxTrig = b; hasPrevCtx = true; setStatus("Previous context trigger learned."); break;
			case LEARN_MAP_NEXT: mapNextTrig = b; hasMapNext = true; setStatus("Next mapping trigger learned."); break;
			case LEARN_MAP_PREV: mapPrevTrig = b; hasMapPrev = true; setStatus("Previous mapping trigger learned."); break;
			case LEARN_MAP_ENCODER: mapEncoderTrig = b; hasMapEncoder = true; setStatus("Mapping encoder trigger learned."); break;
			default: break;
		}
		learnMode = LEARN_NONE;
	}

	void processMidi(const midi::Message& msg, int sourceIndex) {
		if (learnMode != LEARN_NONE) { processLearnMode(msg, sourceIndex); return; }
		if (assignState == ASSIGN_MIDI) { stageMidi(msg, sourceIndex); return; }

		if (hasNextCtx && bindingMatches(nextCtxTrig, msg, sourceIndex, true)) { nextContext(); return; }
		if (hasPrevCtx && bindingMatches(prevCtxTrig, msg, sourceIndex, true)) { prevContext(); return; }
		if (hasMapNext && bindingMatches(mapNextTrig, msg, sourceIndex, true)) { moveMapping(+1); return; }
		if (hasMapPrev && bindingMatches(mapPrevTrig, msg, sourceIndex, true)) { moveMapping(-1); return; }
		if (hasMapEncoder && bindingMatches(mapEncoderTrig, msg, sourceIndex, false)) {
			int v = midiValue(mapEncoderTrig, msg);
			int idx = clamp((int)std::round((clamp((float)v,0.f,127.f)/127.f) * (kMappingsPerContext-1)), 0, kMappingsPerContext-1);
			selectMappingAbsolute(idx);
			return;
		}
		for (int c = 0; c < kContexts; c++) {
			if (contexts[c].hasSwitchTrigger && bindingMatches(contexts[c].switchTrigger, msg, sourceIndex, true)) { setActiveContext(c); return; }
		}

		// Only active context/mapping in Live mode? Spec says active mapping for performance in live mode.
		// In edit mode we still allow listening? Better only apply in live mode to avoid surprises.
		if (isEditMode()) return;
		ContextDef& ctx = contexts[activeContext()];
		MappingSet& ms = ctx.mappings[activeMapping()];
		for (int i = 0; i < kSlotsPerMapping; i++) {
			ControlAssignment& a = ms.slots[i];
			if (!a.enabled || !a.hasTarget) continue;
			if (a.midi.controllerIndex != sourceIndex) continue;
			if (!bindingMatches(a.midi, msg, sourceIndex)) continue;
			applyAssignment(a, midiValue(a.midi, msg));
		}
	}

	void exportConfigDialog() {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "plugin", json_string("ConFlyp"));
		json_object_set_new(rootJ, "module", json_string("ConFlyp"));
		json_object_set_new(rootJ, "formatVersion", json_integer(2));
		json_object_set_new(rootJ, "data", dataToJson());
		char* path = osdialog_file(OSDIALOG_SAVE, NULL, "conflyp-config.json", NULL);
		if (!path) { json_decref(rootJ); return; }
		FILE* f = std::fopen(path, "w");
		if (f) { char* js = json_dumps(rootJ, JSON_INDENT(2)); if (js) { std::fputs(js, f); free(js); } std::fclose(f); }
		free(path);
		json_decref(rootJ);
	}
	bool importConfigDialog() {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path) return false;
		json_error_t error; json_t* rootJ = json_load_file(path, 0, &error); free(path);
		if (!rootJ) return false;
		json_t* dataJ = json_object_get(rootJ, "data");
		if (dataJ && json_is_object(dataJ)) dataFromJson(dataJ); else dataFromJson(rootJ);
		json_decref(rootJ);
		setStatus("Config imported.");
		return true;
	}

	void process(const ProcessArgs& args) override {
		argsFrame = args.frame;

		if (assignTrig.process(params[ASSIGN_PARAM].getValue() >= 0.5f)) startAssign();
		if (confirmTrig.process(params[CONFIRM_PARAM].getValue() >= 0.5f)) confirmAssign();
		if (cancelTrig.process(params[CANCEL_PARAM].getValue() >= 0.5f)) cancelAssign();

		for (int i = 0; i < kControllers; i++) {
			midi::Message msg;
			while (controllerInputs[i].tryPop(&msg, argsFrame)) {
				processMidi(msg, i);
			}
		}
	}


	json_t* bindingToJson(const MidiBinding& b) {
		json_t* j = json_object();
		json_object_set_new(j, "controllerIndex", json_integer(b.controllerIndex));
		json_object_set_new(j, "deviceName", json_string(b.deviceName.c_str()));
		json_object_set_new(j, "driverId", json_integer(b.driverId));
		json_object_set_new(j, "deviceId", json_integer(b.deviceId));
		json_object_set_new(j, "channel", json_integer(b.channel));
		json_object_set_new(j, "type", json_integer(b.type));
		json_object_set_new(j, "number", json_integer(b.number));
		return j;
	}
	void bindingFromJson(const json_t* j, MidiBinding& b) {
		if (!j || !json_is_object(j)) return;
		json_t* v;
		if ((v = json_object_get(j, "controllerIndex")) && json_is_integer(v)) b.controllerIndex = clamp((int)json_integer_value(v), 0, kControllers-1);
		if ((v = json_object_get(j, "deviceName")) && json_is_string(v)) b.deviceName = json_string_value(v);
		if ((v = json_object_get(j, "driverId")) && json_is_integer(v)) b.driverId = (int)json_integer_value(v);
		if ((v = json_object_get(j, "deviceId")) && json_is_integer(v)) b.deviceId = (int)json_integer_value(v);
		if ((v = json_object_get(j, "channel")) && json_is_number(v)) b.channel = clamp((int)json_number_value(v), 0, 16);
		if ((v = json_object_get(j, "type")) && json_is_integer(v)) b.type = clamp((int)json_integer_value(v), 0, MSG_TYPE_LEN-1);
		if ((v = json_object_get(j, "number")) && json_is_number(v)) b.number = clamp((int)json_number_value(v), 0, 127);
	}
	json_t* assignmentToJson(const ControlAssignment& a) {
		json_t* j = json_object();
		json_object_set_new(j, "enabled", json_boolean(a.enabled));
		json_object_set_new(j, "hasTarget", json_boolean(a.hasTarget));
		json_object_set_new(j, "targetModuleId", json_integer((json_int_t)a.targetModuleId));
		json_object_set_new(j, "targetParamId", json_integer(a.targetParamId));
		json_object_set_new(j, "targetModuleName", json_string(a.targetModuleName.c_str()));
		json_object_set_new(j, "targetParamName", json_string(a.targetParamName.c_str()));
		json_object_set_new(j, "midi", bindingToJson(a.midi));
		json_object_set_new(j, "minValue", json_real(a.minValue));
		json_object_set_new(j, "maxValue", json_real(a.maxValue));
		json_object_set_new(j, "slewMs", json_real(a.slewMs));
		return j;
	}
	void assignmentFromJson(const json_t* j, ControlAssignment& a) {
		if (!j || !json_is_object(j)) return;
		json_t* v;
		if ((v = json_object_get(j, "enabled"))) a.enabled = json_is_true(v);
		if ((v = json_object_get(j, "hasTarget"))) a.hasTarget = json_is_true(v);
		if ((v = json_object_get(j, "targetModuleId")) && json_is_integer(v)) a.targetModuleId = json_integer_value(v);
		if ((v = json_object_get(j, "targetParamId")) && json_is_integer(v)) a.targetParamId = (int)json_integer_value(v);
		if ((v = json_object_get(j, "targetModuleName")) && json_is_string(v)) a.targetModuleName = json_string_value(v);
		if ((v = json_object_get(j, "targetParamName")) && json_is_string(v)) a.targetParamName = json_string_value(v);
		if ((v = json_object_get(j, "midi"))) bindingFromJson(v, a.midi);
		if ((v = json_object_get(j, "minValue")) && json_is_number(v)) a.minValue = clamp((float)json_number_value(v), 0.f, 1.f);
		if ((v = json_object_get(j, "maxValue")) && json_is_number(v)) a.maxValue = clamp((float)json_number_value(v), 0.f, 1.f);
		if ((v = json_object_get(j, "slewMs")) && json_is_number(v)) a.slewMs = clamp((float)json_number_value(v), 0.f, 2000.f);
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "formatVersion", json_integer(2));
		json_object_set_new(rootJ, "mode", json_integer((int)params[MODE_PARAM].getValue()));
		json_object_set_new(rootJ, "selectedContext", json_integer(selectedContext()));
		json_object_set_new(rootJ, "activeContext", json_integer(activeContext()));
		json_object_set_new(rootJ, "selectedMapping", json_integer(selectedMapping()));
		json_object_set_new(rootJ, "activeMapping", json_integer(activeMapping()));
		json_t* ctxs = json_array();
		for (int c = 0; c < kContexts; c++) {
			json_t* cj = json_object();
			json_object_set_new(cj, "name", json_string(contexts[c].name.c_str()));
			json_object_set_new(cj, "enabled", json_boolean(contexts[c].enabled));
			json_object_set_new(cj, "hasSwitchTrigger", json_boolean(contexts[c].hasSwitchTrigger));
			json_object_set_new(cj, "switchTrigger", bindingToJson(contexts[c].switchTrigger));
			json_t* maps = json_array();
			for (int m = 0; m < kMappingsPerContext; m++) {
				json_t* mj = json_object();
				json_object_set_new(mj, "name", json_string(contexts[c].mappings[m].name.c_str()));
				json_t* slots = json_array();
				for (int s = 0; s < kSlotsPerMapping; s++) {
					json_array_append_new(slots, assignmentToJson(contexts[c].mappings[m].slots[s]));
				}
				json_object_set_new(mj, "slots", slots);
				json_array_append_new(maps, mj);
			}
			json_object_set_new(cj, "mappings", maps);
			json_array_append_new(ctxs, cj);
		}
		json_object_set_new(rootJ, "contexts", ctxs);

		json_t* ctrls = json_array();
		for (int i = 0; i < kControllers; i++) {
			json_t* cj = json_object();
			json_t* midiJ = controllerInputs[i].toJson();
			if (midiJ) json_object_set_new(cj, "midiInput", midiJ);
			json_array_append_new(ctrls, cj);
		}
		json_object_set_new(rootJ, "controllers", ctrls);

		json_object_set_new(rootJ, "hasNextCtx", json_boolean(hasNextCtx));
		json_object_set_new(rootJ, "nextCtxTrig", bindingToJson(nextCtxTrig));
		json_object_set_new(rootJ, "hasPrevCtx", json_boolean(hasPrevCtx));
		json_object_set_new(rootJ, "prevCtxTrig", bindingToJson(prevCtxTrig));
		json_object_set_new(rootJ, "hasMapNext", json_boolean(hasMapNext));
		json_object_set_new(rootJ, "mapNextTrig", bindingToJson(mapNextTrig));
		json_object_set_new(rootJ, "hasMapPrev", json_boolean(hasMapPrev));
		json_object_set_new(rootJ, "mapPrevTrig", bindingToJson(mapPrevTrig));
		json_object_set_new(rootJ, "hasMapEncoder", json_boolean(hasMapEncoder));
		json_object_set_new(rootJ, "mapEncoderTrig", bindingToJson(mapEncoderTrig));
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ) return;
		json_t* v;
		if ((v = json_object_get(rootJ, "mode")) && json_is_number(v)) params[MODE_PARAM].setValue(clamp((float)json_number_value(v), 0.f, 1.f));
		if ((v = json_object_get(rootJ, "selectedContext")) && json_is_integer(v)) params[CONTEXT_PARAM].setValue(clamp((int)json_integer_value(v), 0, kContexts-1));
		if ((v = json_object_get(rootJ, "activeContext")) && json_is_integer(v)) params[ACTIVE_CONTEXT_PARAM].setValue(clamp((int)json_integer_value(v), 0, kContexts-1));
		if ((v = json_object_get(rootJ, "selectedMapping")) && json_is_integer(v)) params[MAPPING_PARAM].setValue(clamp((int)json_integer_value(v), 0, kMappingsPerContext-1));
		if ((v = json_object_get(rootJ, "activeMapping")) && json_is_integer(v)) params[ACTIVE_MAPPING_PARAM].setValue(clamp((int)json_integer_value(v), 0, kMappingsPerContext-1));

		json_t* ctxs = json_object_get(rootJ, "contexts");
		if (ctxs && json_is_array(ctxs)) {
			size_t n = std::min((size_t)kContexts, json_array_size(ctxs));
			for (size_t c = 0; c < n; c++) {
				json_t* cj = json_array_get(ctxs, c);
				if (!cj || !json_is_object(cj)) continue;
				if ((v = json_object_get(cj, "name")) && json_is_string(v)) contexts[c].name = json_string_value(v);
				if ((v = json_object_get(cj, "enabled"))) contexts[c].enabled = json_is_true(v);
				if ((v = json_object_get(cj, "hasSwitchTrigger"))) contexts[c].hasSwitchTrigger = json_is_true(v);
				if ((v = json_object_get(cj, "switchTrigger"))) bindingFromJson(v, contexts[c].switchTrigger);
				json_t* maps = json_object_get(cj, "mappings");
				if (maps && json_is_array(maps)) {
					size_t mn = std::min((size_t)kMappingsPerContext, json_array_size(maps));
					for (size_t m = 0; m < mn; m++) {
						json_t* mj = json_array_get(maps, m);
						if (!mj || !json_is_object(mj)) continue;
						if ((v = json_object_get(mj, "name")) && json_is_string(v)) contexts[c].mappings[m].name = json_string_value(v);
						json_t* slots = json_object_get(mj, "slots");
						if (slots && json_is_array(slots)) {
							size_t sn = std::min((size_t)kSlotsPerMapping, json_array_size(slots));
							for (size_t s = 0; s < sn; s++) assignmentFromJson(json_array_get(slots, s), contexts[c].mappings[m].slots[s]);
						}
					}
				}
			}
		}

		json_t* ctrls = json_object_get(rootJ, "controllers");
		if (ctrls && json_is_array(ctrls)) {
			size_t n = std::min((size_t)kControllers, json_array_size(ctrls));
			for (size_t i = 0; i < n; i++) {
				json_t* cj = json_array_get(ctrls, i);
				if (!cj || !json_is_object(cj)) continue;
				json_t* midiJ = json_object_get(cj, "midiInput");
				if (midiJ) controllerInputs[i].fromJson(midiJ);
			}
		}

		if ((v = json_object_get(rootJ, "hasNextCtx"))) hasNextCtx = json_is_true(v);
		if ((v = json_object_get(rootJ, "nextCtxTrig"))) bindingFromJson(v, nextCtxTrig);
		if ((v = json_object_get(rootJ, "hasPrevCtx"))) hasPrevCtx = json_is_true(v);
		if ((v = json_object_get(rootJ, "prevCtxTrig"))) bindingFromJson(v, prevCtxTrig);
		if ((v = json_object_get(rootJ, "hasMapNext"))) hasMapNext = json_is_true(v);
		if ((v = json_object_get(rootJ, "mapNextTrig"))) bindingFromJson(v, mapNextTrig);
		if ((v = json_object_get(rootJ, "hasMapPrev"))) hasMapPrev = json_is_true(v);
		if ((v = json_object_get(rootJ, "mapPrevTrig"))) bindingFromJson(v, mapPrevTrig);
		if ((v = json_object_get(rootJ, "hasMapEncoder"))) hasMapEncoder = json_is_true(v);
		if ((v = json_object_get(rootJ, "mapEncoderTrig"))) bindingFromJson(v, mapEncoderTrig);

		// Backward-ish safety: if only one controller is set, keep it as controller 1 default.
		int setCount = 0; for (int i=0;i<kControllers;i++) if (controllerIsSet(i)) setCount++;
		(void)setCount;
	}
};

struct ConFlypWidget : ModuleWidget {
	void step() override {
		ModuleWidget::step();
		auto* m = dynamic_cast<ConFlyp*>(module);
		if (!m || !APP || !APP->scene || !APP->scene->rack) return;
		if (m->assignState == ConFlyp::ASSIGN_TARGET) {
			ParamWidget* touched = APP->scene->rack->getTouchedParam();
			if (touched && touched->getParamQuantity()) {
				ParamQuantity* pq = touched->getParamQuantity();
				if (pq && pq->module && pq->module != m) {
					if ((int64_t)pq->module->id != m->lastTouchedModuleId || pq->paramId != m->lastTouchedParamId) {
						m->lastTouchedModuleId = pq->module->id;
						m->lastTouchedParamId = pq->paramId;
						m->captureTarget(pq->module, pq->paramId);
					}
				}
			}
		}
	}

	ConFlypWidget(ConFlyp* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/ConFlyp.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		float x = 20.f;
		// Mode / context / mapping / status (contiguous group)
		addParam(createParamCentered<CKSS>(Vec(x, 45.f), module, ConFlyp::MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 28.f, 45.f), module, ConFlyp::CONTEXT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 56.f, 45.f), module, ConFlyp::ACTIVE_CONTEXT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 84.f, 45.f), module, ConFlyp::MAPPING_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 112.f, 45.f), module, ConFlyp::ACTIVE_MAPPING_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 140.f, 45.f), module, ConFlyp::STATUS_PARAM));

		// Assignment actions
		addParam(createParamCentered<VCVButton>(Vec(x + 20.f, 85.f), module, ConFlyp::ASSIGN_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x + 60.f, 85.f), module, ConFlyp::CONFIRM_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x + 100.f, 85.f), module, ConFlyp::CANCEL_PARAM));
	}

	void appendContextMenu(Menu* menu) override {
		auto* m = dynamic_cast<ConFlyp*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("MIDI controllers (1-4)"));
		for (int i = 0; i < kControllers; i++) {
			menu->addChild(createSubmenuItem(string::f("Controller %d MIDI device", i + 1), m->controllerInputs[i].getDeviceName(m->controllerInputs[i].deviceId), [=](Menu* sub) {
				appendMidiMenu(sub, &m->controllerInputs[i]);
			}));
		}

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Assign controls", "", [=]() { m->startAssign(); }));
		menu->addChild(createMenuItem("Show selected mapping status", "", [=]() {
			auto& ms = m->contexts[m->selectedContext()].mappings[m->selectedMapping()];
			int used = 0; for (int i=0;i<kSlotsPerMapping;i++) if (ms.slots[i].hasTarget) used++;
			m->setStatus(string::f("Context %d Mapping %d: %d/%d slots used.", m->selectedContext()+1, m->selectedMapping()+1, used, kSlotsPerMapping));
		}));
		menu->addChild(createMenuItem("Confirm assignments", "", [=]() { m->confirmAssign(); }));
		menu->addChild(createMenuItem("Cancel assignments", "", [=]() { m->cancelAssign(); }));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Learn context switch for selected context", "", [=]() { m->learnMode = ConFlyp::LEARN_CTX_SWITCH; m->setStatus("Move MIDI control for context switch."); }));
		menu->addChild(createMenuItem("Learn next context trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_NEXT_CTX; m->setStatus("Move MIDI control for next context."); }));
		menu->addChild(createMenuItem("Learn previous context trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_PREV_CTX; m->setStatus("Move MIDI control for previous context."); }));
		menu->addChild(createMenuItem("Learn next mapping trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_MAP_NEXT; m->setStatus("Move MIDI control for next mapping."); }));
		menu->addChild(createMenuItem("Learn previous mapping trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_MAP_PREV; m->setStatus("Move MIDI control for previous mapping."); }));
		menu->addChild(createMenuItem("Learn mapping encoder/CC trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_MAP_ENCODER; m->setStatus("Move MIDI encoder/CC for mapping selection."); }));
		menu->addChild(createMenuItem("Clear context switch for selected context", "", [=]() { m->contexts[m->selectedContext()].hasSwitchTrigger = false; m->contexts[m->selectedContext()].switchTrigger = MidiBinding(); m->setStatus("Context switch cleared."); }));
		menu->addChild(createMenuItem("Clear context/navigation triggers", "", [=]() { m->hasNextCtx=m->hasPrevCtx=m->hasMapNext=m->hasMapPrev=m->hasMapEncoder=false; m->nextCtxTrig=m->prevCtxTrig=m->mapNextTrig=m->mapPrevTrig=m->mapEncoderTrig=MidiBinding(); m->setStatus("Navigation triggers cleared."); }));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Clear selected mapping assignments", "", [=]() {
			auto& ms = m->contexts[m->selectedContext()].mappings[m->selectedMapping()];
			for (int i=0;i<kSlotsPerMapping;i++) ms.slots[i] = ControlAssignment();
			m->setStatus("Selected mapping cleared.");
		}));
		menu->addChild(createMenuItem("Clear all mappings in selected context", "", [=]() {
			for (int mp=0; mp<kMappingsPerContext; mp++)
				for (int i=0;i<kSlotsPerMapping;i++) m->contexts[m->selectedContext()].mappings[mp].slots[i] = ControlAssignment();
			m->setStatus("Selected context mappings cleared.");
		}));
		menu->addChild(createMenuItem("Copy selected mapping", "", [=]() {
			m->clipboardMapping = m->contexts[m->selectedContext()].mappings[m->selectedMapping()];
			m->hasClipboardMapping = true;
			m->setStatus("Mapping copied.");
		}));
		menu->addChild(createMenuItem("Paste to selected mapping", "", [=]() {
			if (!m->hasClipboardMapping) { m->setStatus("No mapping copied."); return; }
			m->contexts[m->selectedContext()].mappings[m->selectedMapping()] = m->clipboardMapping;
			m->setStatus("Mapping pasted.");
		}));
		menu->addChild(createMenuItem("Copy selected context", "", [=]() {
			m->clipboardContext = m->contexts[m->selectedContext()];
			m->hasClipboardContext = true;
			m->setStatus("Context copied.");
		}));
		menu->addChild(createMenuItem("Paste to selected context", "", [=]() {
			if (!m->hasClipboardContext) { m->setStatus("No context copied."); return; }
			m->contexts[m->selectedContext()] = m->clipboardContext;
			m->setStatus("Context pasted.");
		}));
		menu->addChild(createMenuItem("Export config JSON...", "", [=]() { m->exportConfigDialog(); }));
		menu->addChild(createMenuItem("Import config JSON...", "", [=]() { m->importConfigDialog(); }));
	}
};

Model* modelConFlyp = createModel<ConFlyp, ConFlypWidget>("ConFlyp");
