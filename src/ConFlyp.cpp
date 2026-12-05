#include "plugin.hpp"
#include <osdialog.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

struct ConFlyp : Module {
	static constexpr int CONTEXT_COUNT = 16;
	static constexpr int MAPPINGS_PER_CONTEXT = 4;

	enum ParamId {
		CONTEXT_PARAM,
		ACTIVE_CONTEXT_PARAM,
		MAPPING_PARAM,
		ASSIGN_PARAM,
		CONFIRM_PARAM,
		CANCEL_PARAM,
		MAPPING_ENABLED_PARAM,
		MESSAGE_TYPE_PARAM,
		MIDI_CHANNEL_PARAM,
		MIDI_NUMBER_PARAM,
		MIN_PARAM,
		MAX_PARAM,
		SLEW_PARAM,
		STATUS_PARAM,
		PARAMS_LEN
	};
	enum InputId { INPUTS_LEN };
	enum OutputId { OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	enum MessageType {
		MESSAGE_CC = 0,
		MESSAGE_NOTE = 1,
		MESSAGE_PITCH_BEND = 2,
		MESSAGE_PROGRAM_CHANGE = 3,
		MESSAGE_TYPE_LEN = 4
	};

	struct MidiBinding {
		std::string deviceName;
		int driverId = -1;
		int deviceId = -1;
		int channel = 0; // 0 omni, 1-16
		MessageType type = MESSAGE_CC;
		int number = 0;
	};

	struct Mapping {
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

	struct Context {
		std::string name;
		bool enabled = true;
		std::array<Mapping, MAPPINGS_PER_CONTEXT> mappings{};
		MidiBinding switchTrigger;
		bool hasSwitchTrigger = false;
	};

	struct ContextParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Context %d", clamp(v, 1, CONTEXT_COUNT));
		}
	};
	struct ActiveContextParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Active context %d", clamp(v, 1, CONTEXT_COUNT));
		}
	};
	struct MappingParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Mapping %d", clamp(v, 1, MAPPINGS_PER_CONTEXT));
		}
	};
	struct StatusParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<ConFlyp*>(module);
			return m ? m->statusText : "Idle";
		}
	};

	std::array<Context, CONTEXT_COUNT> contexts{};
	Context clipboardContext;
	bool clipboardHasContext = false;
	std::string statusText = "Idle";
	std::string mappedTargetText = "Empty";
	std::string lastMidiValueText = "None";
	int activeContext = 0;

	midi::InputQueue midiInput;
	int64_t argsFrame = 0;

	enum AssignState { ASSIGN_IDLE=0, ASSIGN_TARGET=1, ASSIGN_MIDI=2 };
	AssignState assignState = ASSIGN_IDLE;
	struct StagedMapping { int index = -1; Mapping mapping; };
	std::vector<StagedMapping> staged;
	int assignNextIndex = 0;
	int assignCurrentIndex = -1;
	Mapping assignPending;
	int64_t lastTouchedModuleId = -1;
	int lastTouchedParamId = -1;

	// learn modes for switches/navigation
	enum LearnMode { LEARN_NONE=0, LEARN_CONTEXT_SWITCH=1, LEARN_NEXT_CONTEXT=2, LEARN_PREV_CONTEXT=3, LEARN_MAP_NEXT=4, LEARN_MAP_PREV=5, LEARN_MAP_ENCODER=6 };
	LearnMode learnMode = LEARN_NONE;
	MidiBinding nextContextTrigger; bool hasNextContextTrigger=false;
	MidiBinding prevContextTrigger; bool hasPrevContextTrigger=false;
	MidiBinding mapNextTrigger; bool hasMapNextTrigger=false;
	MidiBinding mapPrevTrigger; bool hasMapPrevTrigger=false;
	MidiBinding mapEncoderTrigger; bool hasMapEncoderTrigger=false;

	dsp::SchmittTrigger assignTrigger;
	dsp::SchmittTrigger confirmTrigger;
	dsp::SchmittTrigger cancelTrigger;

	ConFlyp() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam<ContextParamQuantity>(CONTEXT_PARAM, 0.f, CONTEXT_COUNT - 1, 0.f, "Context");
		paramQuantities[CONTEXT_PARAM]->snapEnabled = true;
		configParam<ActiveContextParamQuantity>(ACTIVE_CONTEXT_PARAM, 0.f, CONTEXT_COUNT - 1, 0.f, "Active context");
		paramQuantities[ACTIVE_CONTEXT_PARAM]->snapEnabled = true;
		configParam<MappingParamQuantity>(MAPPING_PARAM, 0.f, MAPPINGS_PER_CONTEXT - 1, 0.f, "Mapping");
		paramQuantities[MAPPING_PARAM]->snapEnabled = true;
		configButton(ASSIGN_PARAM, "Assign to context");
		configButton(CONFIRM_PARAM, "Confirm assignments");
		configButton(CANCEL_PARAM, "Cancel assignments");
		configSwitch(MAPPING_ENABLED_PARAM, 0.f, 1.f, 1.f, "Mapping enabled", {"Off", "On"});
		configSwitch(MESSAGE_TYPE_PARAM, 0.f, MESSAGE_TYPE_LEN - 1, 0.f, "MIDI message type", {"CC", "Note", "Pitch Bend", "Program Change"});
		paramQuantities[MESSAGE_TYPE_PARAM]->snapEnabled = true;
		configParam(MIDI_CHANNEL_PARAM, 0.f, 16.f, 0.f, "MIDI channel");
		paramQuantities[MIDI_CHANNEL_PARAM]->snapEnabled = true;
		configParam(MIDI_NUMBER_PARAM, 0.f, 127.f, 0.f, "MIDI number");
		paramQuantities[MIDI_NUMBER_PARAM]->snapEnabled = true;
		configParam(MIN_PARAM, 0.f, 1.f, 0.f, "Minimum", "%", 0.f, 100.f);
		configParam(MAX_PARAM, 0.f, 1.f, 1.f, "Maximum", "%", 0.f, 100.f);
		configParam(SLEW_PARAM, 0.f, 2.f, 0.f, "Slew", " ms", 0.f, 1000.f);
		configParam<StatusParamQuantity>(STATUS_PARAM, 0.f, 31.f, 0.f, "Status");
		paramQuantities[STATUS_PARAM]->snapEnabled = true;

		for (int i = 0; i < CONTEXT_COUNT; i++)
			contexts[i].name = string::f("Context %d", i + 1);
	}

	int selectedContext() {
		return clamp((int) std::round(params[CONTEXT_PARAM].getValue()), 0, CONTEXT_COUNT - 1);
	}
	int selectedMapping() {
		return clamp((int) std::round(params[MAPPING_PARAM].getValue()), 0, MAPPINGS_PER_CONTEXT - 1);
	}

	void setStatus(const std::string& s) {
		if (statusText == s) return;
		statusText = s;
		float v = params[STATUS_PARAM].getValue();
		v += 1.f; if (v > 31.f) v = 0.f;
		params[STATUS_PARAM].setValue(v);
	}

	json_t* midiBindingToJson(const MidiBinding& b) const {
		json_t* j = json_object();
		json_object_set_new(j, "deviceName", json_string(b.deviceName.c_str()));
		json_object_set_new(j, "driverId", json_integer(b.driverId));
		json_object_set_new(j, "deviceId", json_integer(b.deviceId));
		json_object_set_new(j, "channel", json_integer(b.channel));
		json_object_set_new(j, "type", json_integer((int) b.type));
		json_object_set_new(j, "number", json_integer(b.number));
		return j;
	}

	void midiBindingFromJson(const json_t* j, MidiBinding& b) {
		if (!j || !json_is_object(j)) return;
		json_t* v;
		if ((v = json_object_get(j, "deviceName")) && json_is_string(v)) b.deviceName = json_string_value(v);
		if ((v = json_object_get(j, "driverId")) && json_is_integer(v)) b.driverId = (int) json_integer_value(v);
		if ((v = json_object_get(j, "deviceId")) && json_is_integer(v)) b.deviceId = (int) json_integer_value(v);
		if ((v = json_object_get(j, "channel")) && json_is_number(v)) b.channel = clamp((int) json_number_value(v), 0, 16);
		if ((v = json_object_get(j, "type")) && json_is_integer(v)) b.type = (MessageType) clamp((int) json_integer_value(v), 0, MESSAGE_TYPE_LEN - 1);
		if ((v = json_object_get(j, "number")) && json_is_number(v)) b.number = clamp((int) json_number_value(v), 0, 127);
	}

	json_t* mappingToJson(const Mapping& m) const {
		json_t* j = json_object();
		json_object_set_new(j, "enabled", json_boolean(m.enabled));
		json_object_set_new(j, "hasTarget", json_boolean(m.hasTarget));
		json_object_set_new(j, "targetModuleId", json_integer((json_int_t) m.targetModuleId));
		json_object_set_new(j, "targetParamId", json_integer(m.targetParamId));
		json_object_set_new(j, "targetModuleName", json_string(m.targetModuleName.c_str()));
		json_object_set_new(j, "targetParamName", json_string(m.targetParamName.c_str()));
		json_object_set_new(j, "midi", midiBindingToJson(m.midi));
		json_object_set_new(j, "minValue", json_real(m.minValue));
		json_object_set_new(j, "maxValue", json_real(m.maxValue));
		json_object_set_new(j, "slewMs", json_real(m.slewMs));
		return j;
	}

	void mappingFromJson(const json_t* j, Mapping& m) {
		if (!j || !json_is_object(j)) return;
		json_t* v;
		if ((v = json_object_get(j, "enabled"))) m.enabled = json_is_true(v);
		if ((v = json_object_get(j, "hasTarget"))) m.hasTarget = json_is_true(v);
		if ((v = json_object_get(j, "targetModuleId")) && json_is_integer(v)) m.targetModuleId = json_integer_value(v);
		if ((v = json_object_get(j, "targetParamId")) && json_is_integer(v)) m.targetParamId = (int) json_integer_value(v);
		if ((v = json_object_get(j, "targetModuleName")) && json_is_string(v)) m.targetModuleName = json_string_value(v);
		if ((v = json_object_get(j, "targetParamName")) && json_is_string(v)) m.targetParamName = json_string_value(v);
		if ((v = json_object_get(j, "midi"))) midiBindingFromJson(v, m.midi);
		if ((v = json_object_get(j, "minValue")) && json_is_number(v)) m.minValue = clamp((float) json_number_value(v), 0.f, 1.f);
		if ((v = json_object_get(j, "maxValue")) && json_is_number(v)) m.maxValue = clamp((float) json_number_value(v), 0.f, 1.f);
		if ((v = json_object_get(j, "slewMs")) && json_is_number(v)) m.slewMs = clamp((float) json_number_value(v), 0.f, 2000.f);
	}

	bool midiBindingMatches(const MidiBinding& b, const midi::Message& msg) {
		// Device name bound if set: only match when module input is same device name.
		if (!b.deviceName.empty()) {
			std::string current = midiInput.getDeviceName(midiInput.deviceId);
			if (!current.empty() && current != b.deviceName)
				return false;
		}
		int channel = (int) msg.getChannel() + 1; // 1-16
		if (b.channel != 0 && b.channel != channel)
			return false;
		uint8_t status = msg.getStatus();
		switch (b.type) {
			case MESSAGE_CC: return status == 0xb && (int)msg.getNote() == b.number;
			case MESSAGE_NOTE: return (status == 0x9 && msg.getValue() > 0) && (int)msg.getNote() == b.number;
			case MESSAGE_PITCH_BEND: return status == 0xe;
			case MESSAGE_PROGRAM_CHANGE: return status == 0xc && (int)msg.getNote() == b.number;
			default: return false;
		}
	}

	int midiValueFor(const MidiBinding& b, const midi::Message& msg) const {
		uint8_t status = msg.getStatus();
		if (b.type == MESSAGE_CC && status == 0xb) return msg.getValue();
		if (b.type == MESSAGE_NOTE && status == 0x9) return msg.getValue();
		if (b.type == MESSAGE_PITCH_BEND && status == 0xe) return ((int)msg.getValue() << 7 | msg.getNote()) - 8192;
		if (b.type == MESSAGE_PROGRAM_CHANGE && status == 0xc) return msg.getNote();
		return 0;
	}

	float normalizeMidi(const Mapping& m, int value) const {
		float n = 0.f;
		if (m.midi.type == MESSAGE_PITCH_BEND) n = clamp(((float)value + 8192.f) / 16383.f, 0.f, 1.f);
		else n = clamp((float)value / 127.f, 0.f, 1.f);
		return m.minValue + n * (m.maxValue - m.minValue);
	}

	void applyMappingValue(const Mapping& m, int value) {
		if (!m.hasTarget || m.targetModuleId < 0) return;
		Module* target = APP ? APP->engine->getModule(m.targetModuleId) : nullptr;
		if (!target) return;
		if (m.targetParamId < 0 || m.targetParamId >= (int) target->params.size()) return;
		ParamQuantity* pq = target->paramQuantities[m.targetParamId];
		if (!pq) return;
		float t = normalizeMidi(m, value);
		float scaled = pq->getMinValue() + t * (pq->getMaxValue() - pq->getMinValue());
		pq->setValue(scaled);
	}

	void setActiveContext(int idx) {
		activeContext = clamp(idx, 0, CONTEXT_COUNT - 1);
		params[ACTIVE_CONTEXT_PARAM].setValue((float) activeContext);
		setStatus(string::f("Active context: %d - %s", activeContext + 1, contexts[activeContext].name.c_str()));
	}

	void nextContext() { setActiveContext((activeContext + 1) % CONTEXT_COUNT); }
	void prevContext() { setActiveContext((activeContext + CONTEXT_COUNT - 1) % CONTEXT_COUNT); }

	void startAssignment() {
		if (assignState != ASSIGN_IDLE) { setStatus("Assignment already active. Confirm or cancel first."); return; }
		staged.clear();
		assignNextIndex = 0;
		assignCurrentIndex = -1;
		assignPending = Mapping();
		assignState = ASSIGN_TARGET;
		lastTouchedModuleId = -1; lastTouchedParamId = -1;
		setStatus(string::f("Assign context %d: touch target for mapping 1.", selectedContext() + 1));
	}

	void cancelAssignment() {
		staged.clear();
		assignState = ASSIGN_IDLE;
		assignCurrentIndex = -1;
		setStatus("Assignments canceled.");
	}

	void confirmAssignments() {
		if (staged.empty()) { setStatus("No staged assignments to confirm."); return; }
		Context& c = contexts[selectedContext()];
		for (auto& s : staged) {
			if (s.index >= 0 && s.index < MAPPINGS_PER_CONTEXT) c.mappings[s.index] = s.mapping;
		}
		int count = (int) staged.size();
		staged.clear();
		assignState = ASSIGN_IDLE;
		assignCurrentIndex = -1;
		setStatus(string::f("Assignments saved (%d) to %s.", count, c.name.c_str()));
	}

	void captureAssignmentTarget(Module* targetModule, int paramId) {
		if (assignState != ASSIGN_TARGET || !targetModule) return;
		if (targetModule == this) return;
		if (paramId < 0 || paramId >= (int) targetModule->params.size()) return;
		assignCurrentIndex = assignNextIndex;
		assignPending = Mapping();
		assignPending.hasTarget = true;
		assignPending.targetModuleId = targetModule->id;
		assignPending.targetParamId = paramId;
		assignPending.targetModuleName = targetModule->model ? targetModule->model->name : "Module";
		assignPending.targetParamName = targetModule->paramQuantities[paramId] ? targetModule->paramQuantities[paramId]->name : string::f("Param %d", paramId + 1);
		assignState = ASSIGN_MIDI;
		setStatus(string::f("Target captured for mapping %d. Move MIDI control.", assignCurrentIndex + 1));
	}

	void stageAssignmentMidi(const midi::Message& msg) {
		if (assignState != ASSIGN_MIDI) return;
		MidiBinding b;
		b.deviceName = midiInput.getDeviceName(midiInput.deviceId);
		b.driverId = midiInput.driverId;
		b.deviceId = midiInput.deviceId;
		b.channel = (int) msg.getChannel() + 1;
		uint8_t status = msg.getStatus();
		if (status == 0xb) { b.type = MESSAGE_CC; b.number = msg.getNote(); }
		else if (status == 0x9) { b.type = MESSAGE_NOTE; b.number = msg.getNote(); }
		else if (status == 0xe) { b.type = MESSAGE_PITCH_BEND; b.number = 0; }
		else if (status == 0xc) { b.type = MESSAGE_PROGRAM_CHANGE; b.number = msg.getNote(); }
		else return;
		assignPending.midi = b;
		assignPending.enabled = true;
		StagedMapping sm; sm.index = assignCurrentIndex; sm.mapping = assignPending;
		staged.push_back(sm);

		int next = assignCurrentIndex + 1;
		if (next >= MAPPINGS_PER_CONTEXT) {
			assignState = ASSIGN_IDLE;
			setStatus(string::f("Staged %d mappings. Choose Confirm assignments.", (int)staged.size()));
		} else {
			assignNextIndex = next;
			assignCurrentIndex = -1;
			assignState = ASSIGN_TARGET;
			lastTouchedModuleId = -1; lastTouchedParamId = -1;
			setStatus(string::f("Staged mapping %d. Touch target for mapping %d.", next, next + 1));
		}
	}

	void processLearnMode(const midi::Message& msg) {
		MidiBinding b;
		b.deviceName = midiInput.getDeviceName(midiInput.deviceId);
		b.driverId = midiInput.driverId;
		b.deviceId = midiInput.deviceId;
		b.channel = (int) msg.getChannel() + 1;
		uint8_t status = msg.getStatus();
		if (status == 0xb) { b.type = MESSAGE_CC; b.number = msg.getNote(); }
		else if (status == 0x9 && msg.getValue() > 0) { b.type = MESSAGE_NOTE; b.number = msg.getNote(); }
		else if (status == 0xe) { b.type = MESSAGE_PITCH_BEND; b.number = 0; }
		else if (status == 0xc) { b.type = MESSAGE_PROGRAM_CHANGE; b.number = msg.getNote(); }
		else return;

		if (learnMode == LEARN_CONTEXT_SWITCH) { contexts[selectedContext()].switchTrigger = b; contexts[selectedContext()].hasSwitchTrigger = true; setStatus(string::f("Context switch learned for %s.", contexts[selectedContext()].name.c_str())); }
		else if (learnMode == LEARN_NEXT_CONTEXT) { nextContextTrigger = b; hasNextContextTrigger = true; setStatus("Next context trigger learned."); }
		else if (learnMode == LEARN_PREV_CONTEXT) { prevContextTrigger = b; hasPrevContextTrigger = true; setStatus("Previous context trigger learned."); }
		else if (learnMode == LEARN_MAP_NEXT) { mapNextTrigger = b; hasMapNextTrigger = true; setStatus("Next mapping trigger learned."); }
		else if (learnMode == LEARN_MAP_PREV) { mapPrevTrigger = b; hasMapPrevTrigger = true; setStatus("Previous mapping trigger learned."); }
		else if (learnMode == LEARN_MAP_ENCODER) { mapEncoderTrigger = b; hasMapEncoderTrigger = true; setStatus("Mapping encoder trigger learned."); }
		learnMode = LEARN_NONE;
	}

	void processMidiMessage(const midi::Message& msg) {
		if (learnMode != LEARN_NONE) { processLearnMode(msg); return; }
		if (assignState == ASSIGN_MIDI) { stageAssignmentMidi(msg); return; }

		// navigation/switch triggers
		if (hasNextContextTrigger && midiBindingMatches(nextContextTrigger, msg)) { nextContext(); return; }
		if (hasPrevContextTrigger && midiBindingMatches(prevContextTrigger, msg)) { prevContext(); return; }
		if (hasMapNextTrigger && midiBindingMatches(mapNextTrigger, msg)) { params[MAPPING_PARAM].setValue((float) ((selectedMapping() + 1) % MAPPINGS_PER_CONTEXT)); setStatus(string::f("Mapping %d selected.", selectedMapping()+1)); return; }
		if (hasMapPrevTrigger && midiBindingMatches(mapPrevTrigger, msg)) { params[MAPPING_PARAM].setValue((float) ((selectedMapping() + MAPPINGS_PER_CONTEXT - 1) % MAPPINGS_PER_CONTEXT)); setStatus(string::f("Mapping %d selected.", selectedMapping()+1)); return; }
		if (hasMapEncoderTrigger && midiBindingMatches(mapEncoderTrigger, msg)) {
			int v = midiValueFor(mapEncoderTrigger, msg);
			int idx = clamp((int) std::round((v / 127.f) * (MAPPINGS_PER_CONTEXT - 1)), 0, MAPPINGS_PER_CONTEXT - 1);
			params[MAPPING_PARAM].setValue((float) idx);
			setStatus(string::f("Mapping %d selected.", idx+1));
			return;
		}
		for (int c = 0; c < CONTEXT_COUNT; c++) {
			if (contexts[c].hasSwitchTrigger && midiBindingMatches(contexts[c].switchTrigger, msg)) { setActiveContext(c); return; }
		}

		// apply active context mappings only
		Context& c = contexts[activeContext];
		for (int i = 0; i < MAPPINGS_PER_CONTEXT; i++) {
			Mapping& m = c.mappings[i];
			if (!m.enabled || !m.hasTarget) continue;
			if (!midiBindingMatches(m.midi, msg)) continue;
			applyMappingValue(m, midiValueFor(m.midi, msg));
		}
	}

	void exportConfigDialog() {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "plugin", json_string("ConFlyp"));
		json_object_set_new(rootJ, "module", json_string("ConFlyp"));
		json_object_set_new(rootJ, "formatVersion", json_integer(1));
		json_object_set_new(rootJ, "data", dataToJson());
		char* path = osdialog_file(OSDIALOG_SAVE, NULL, "conflyp-config.json", NULL);
		if (!path) { json_decref(rootJ); return; }
		FILE* f = std::fopen(path, "w");
		if (f) { char* s = json_dumps(rootJ, JSON_INDENT(2)); if (s) { std::fputs(s, f); free(s); } std::fclose(f); }
		free(path);
		json_decref(rootJ);
	}
	bool importConfigDialog() {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path) return false;
		json_error_t error; json_t* rootJ = json_load_file(path, 0, &error); free(path);
		if (!rootJ) return false;
		json_t* pluginJ = json_object_get(rootJ, "plugin");
		json_t* moduleJ = json_object_get(rootJ, "module");
		if (!(pluginJ && json_is_string(pluginJ) && std::strcmp(json_string_value(pluginJ), "ConFlyp") == 0 && moduleJ && json_is_string(moduleJ) && std::strcmp(json_string_value(moduleJ), "ConFlyp") == 0)) { json_decref(rootJ); return false; }
		json_t* dataJ = json_object_get(rootJ, "data");
		if (dataJ && json_is_object(dataJ)) dataFromJson(dataJ); else dataFromJson(rootJ);
		json_decref(rootJ);
		return true;
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "formatVersion", json_integer(1));
		json_object_set_new(rootJ, "activeContext", json_integer(activeContext));
		json_object_set_new(rootJ, "selectedContext", json_integer(selectedContext()));
		json_object_set_new(rootJ, "selectedMapping", json_integer(selectedMapping()));

		json_t* contextsJ = json_array();
		for (int c = 0; c < CONTEXT_COUNT; c++) {
			json_t* cj = json_object();
			json_object_set_new(cj, "name", json_string(contexts[c].name.c_str()));
			json_object_set_new(cj, "enabled", json_boolean(contexts[c].enabled));
			json_object_set_new(cj, "hasSwitchTrigger", json_boolean(contexts[c].hasSwitchTrigger));
			json_object_set_new(cj, "switchTrigger", midiBindingToJson(contexts[c].switchTrigger));
			json_t* mapsJ = json_array();
			for (int m = 0; m < MAPPINGS_PER_CONTEXT; m++)
				json_array_append_new(mapsJ, mappingToJson(contexts[c].mappings[m]));
			json_object_set_new(cj, "mappings", mapsJ);
			json_array_append_new(contextsJ, cj);
		}
		json_object_set_new(rootJ, "contexts", contextsJ);

		json_object_set_new(rootJ, "hasNextContextTrigger", json_boolean(hasNextContextTrigger));
		json_object_set_new(rootJ, "nextContextTrigger", midiBindingToJson(nextContextTrigger));
		json_object_set_new(rootJ, "hasPrevContextTrigger", json_boolean(hasPrevContextTrigger));
		json_object_set_new(rootJ, "prevContextTrigger", midiBindingToJson(prevContextTrigger));
		json_object_set_new(rootJ, "hasMapNextTrigger", json_boolean(hasMapNextTrigger));
		json_object_set_new(rootJ, "mapNextTrigger", midiBindingToJson(mapNextTrigger));
		json_object_set_new(rootJ, "hasMapPrevTrigger", json_boolean(hasMapPrevTrigger));
		json_object_set_new(rootJ, "mapPrevTrigger", midiBindingToJson(mapPrevTrigger));
		json_object_set_new(rootJ, "hasMapEncoderTrigger", json_boolean(hasMapEncoderTrigger));
		json_object_set_new(rootJ, "mapEncoderTrigger", midiBindingToJson(mapEncoderTrigger));

		json_t* midiJ = midiInput.toJson();
		if (midiJ) json_object_set_new(rootJ, "midiInput", midiJ);
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ) return;
		json_t* v;
		if ((v = json_object_get(rootJ, "activeContext")) && json_is_integer(v)) activeContext = clamp((int) json_integer_value(v), 0, CONTEXT_COUNT - 1);
		if ((v = json_object_get(rootJ, "selectedContext")) && json_is_integer(v)) params[CONTEXT_PARAM].setValue((float) clamp((int) json_integer_value(v), 0, CONTEXT_COUNT - 1));
		if ((v = json_object_get(rootJ, "selectedMapping")) && json_is_integer(v)) params[MAPPING_PARAM].setValue((float) clamp((int) json_integer_value(v), 0, MAPPINGS_PER_CONTEXT - 1));

		json_t* contextsJ = json_object_get(rootJ, "contexts");
		if (contextsJ && json_is_array(contextsJ)) {
			size_t n = std::min((size_t) CONTEXT_COUNT, json_array_size(contextsJ));
			for (size_t c = 0; c < n; c++) {
				json_t* cj = json_array_get(contextsJ, c);
				if (!cj || !json_is_object(cj)) continue;
				if ((v = json_object_get(cj, "name")) && json_is_string(v)) contexts[c].name = json_string_value(v);
				if ((v = json_object_get(cj, "enabled"))) contexts[c].enabled = json_is_true(v);
				if ((v = json_object_get(cj, "hasSwitchTrigger"))) contexts[c].hasSwitchTrigger = json_is_true(v);
				if ((v = json_object_get(cj, "switchTrigger"))) midiBindingFromJson(v, contexts[c].switchTrigger);
				json_t* mapsJ = json_object_get(cj, "mappings");
				if (mapsJ && json_is_array(mapsJ)) {
					size_t mn = std::min((size_t) MAPPINGS_PER_CONTEXT, json_array_size(mapsJ));
					for (size_t m = 0; m < mn; m++) {
						mappingFromJson(json_array_get(mapsJ, m), contexts[c].mappings[m]);
					}
				}
			}
		}
		if ((v = json_object_get(rootJ, "hasNextContextTrigger"))) hasNextContextTrigger = json_is_true(v);
		if ((v = json_object_get(rootJ, "nextContextTrigger"))) midiBindingFromJson(v, nextContextTrigger);
		if ((v = json_object_get(rootJ, "hasPrevContextTrigger"))) hasPrevContextTrigger = json_is_true(v);
		if ((v = json_object_get(rootJ, "prevContextTrigger"))) midiBindingFromJson(v, prevContextTrigger);
		if ((v = json_object_get(rootJ, "hasMapNextTrigger"))) hasMapNextTrigger = json_is_true(v);
		if ((v = json_object_get(rootJ, "mapNextTrigger"))) midiBindingFromJson(v, mapNextTrigger);
		if ((v = json_object_get(rootJ, "hasMapPrevTrigger"))) hasMapPrevTrigger = json_is_true(v);
		if ((v = json_object_get(rootJ, "mapPrevTrigger"))) midiBindingFromJson(v, mapPrevTrigger);
		if ((v = json_object_get(rootJ, "hasMapEncoderTrigger"))) hasMapEncoderTrigger = json_is_true(v);
		if ((v = json_object_get(rootJ, "mapEncoderTrigger"))) midiBindingFromJson(v, mapEncoderTrigger);

		json_t* midiJ = json_object_get(rootJ, "midiInput");
		if (midiJ) midiInput.fromJson(midiJ);

		params[ACTIVE_CONTEXT_PARAM].setValue((float) activeContext);
	}

	void process(const ProcessArgs& args) override {
		argsFrame = args.frame;
		activeContext = clamp((int) std::round(params[ACTIVE_CONTEXT_PARAM].getValue()), 0, CONTEXT_COUNT - 1);

		if (assignTrigger.process(params[ASSIGN_PARAM].getValue() >= 0.5f)) startAssignment();
		if (confirmTrigger.process(params[CONFIRM_PARAM].getValue() >= 0.5f)) confirmAssignments();
		if (cancelTrigger.process(params[CANCEL_PARAM].getValue() >= 0.5f)) cancelAssignment();

		midi::Message msg;
		while (midiInput.tryPop(&msg, argsFrame)) {
			processMidiMessage(msg);
		}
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
						m->captureAssignmentTarget(pq->module, pq->paramId);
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
		addParam(createParamCentered<RoundBlackKnob>(Vec(x, 40.f), module, ConFlyp::CONTEXT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 30.f, 40.f), module, ConFlyp::ACTIVE_CONTEXT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 60.f, 40.f), module, ConFlyp::MAPPING_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 90.f, 40.f), module, ConFlyp::STATUS_PARAM));

		addParam(createParamCentered<VCVButton>(Vec(x, 70.f), module, ConFlyp::ASSIGN_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x + 30.f, 70.f), module, ConFlyp::CONFIRM_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x + 60.f, 70.f), module, ConFlyp::CANCEL_PARAM));

		addParam(createParamCentered<CKSS>(Vec(x, 100.f), module, ConFlyp::MAPPING_ENABLED_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 30.f, 100.f), module, ConFlyp::MESSAGE_TYPE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 60.f, 100.f), module, ConFlyp::MIDI_CHANNEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 90.f, 100.f), module, ConFlyp::MIDI_NUMBER_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(x, 130.f), module, ConFlyp::MIN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 30.f, 130.f), module, ConFlyp::MAX_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 60.f, 130.f), module, ConFlyp::SLEW_PARAM));
	}

	void appendContextMenu(Menu* menu) override {
		auto* m = dynamic_cast<ConFlyp*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("MIDI setup"));
		appendMidiMenu(menu, &m->midiInput);

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Assign to context", "", [=]() { m->startAssignment(); }));
		menu->addChild(createMenuItem("Confirm assignments", "", [=]() { m->confirmAssignments(); }));
		menu->addChild(createMenuItem("Cancel assignments", "", [=]() { m->cancelAssignment(); }));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Learn context switch for selected context", "", [=]() { m->learnMode = ConFlyp::LEARN_CONTEXT_SWITCH; m->setStatus("Move MIDI control for context switch."); }));
		menu->addChild(createMenuItem("Learn next context trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_NEXT_CONTEXT; m->setStatus("Move MIDI control for next context."); }));
		menu->addChild(createMenuItem("Learn previous context trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_PREV_CONTEXT; m->setStatus("Move MIDI control for previous context."); }));
		menu->addChild(createMenuItem("Learn next mapping trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_MAP_NEXT; m->setStatus("Move MIDI control for next mapping."); }));
		menu->addChild(createMenuItem("Learn previous mapping trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_MAP_PREV; m->setStatus("Move MIDI control for previous mapping."); }));
		menu->addChild(createMenuItem("Learn mapping encoder/CC trigger", "", [=]() { m->learnMode = ConFlyp::LEARN_MAP_ENCODER; m->setStatus("Move MIDI encoder/CC for mapping selection."); }));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Clear context switch for selected context", "", [=]() {
			m->contexts[m->selectedContext()].hasSwitchTrigger = false;
			m->contexts[m->selectedContext()].switchTrigger = ConFlyp::MidiBinding();
			m->setStatus("Context switch cleared.");
		}));
		menu->addChild(createMenuItem("Clear mapping navigation controls", "", [=]() {
			m->hasMapNextTrigger = m->hasMapPrevTrigger = m->hasMapEncoderTrigger = false;
			m->mapNextTrigger = m->mapPrevTrigger = m->mapEncoderTrigger = ConFlyp::MidiBinding();
			m->setStatus("Mapping navigation controls cleared.");
		}));
		menu->addChild(createMenuItem("Clear selected context mappings", "", [=]() {
			for (int i = 0; i < ConFlyp::MAPPINGS_PER_CONTEXT; i++) m->contexts[m->selectedContext()].mappings[i] = ConFlyp::Mapping();
			m->setStatus("Selected context mappings cleared.");
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Copy selected context", "", [=]() {
			m->clipboardContext = m->contexts[m->selectedContext()];
			m->clipboardHasContext = true;
			m->setStatus("Context copied.");
		}));
		menu->addChild(createMenuItem("Paste selected context", "", [=]() {
			if (!m->clipboardHasContext) { m->setStatus("No copied context."); return; }
			m->contexts[m->selectedContext()] = m->clipboardContext;
			m->setStatus("Context pasted.");
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Export contexts/config (JSON)...", "", [=]() { m->exportConfigDialog(); }));
		menu->addChild(createMenuItem("Import contexts/config (JSON)...", "", [=]() { m->importConfigDialog(); }));
	}
};

Model* modelConFlyp = createModel<ConFlyp, ConFlypWidget>("ConFlyp");
