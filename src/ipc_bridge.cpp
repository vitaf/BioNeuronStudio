// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "ipc_bridge.h"
#include "ipc_protocol.h"
#include <cstdio>
#include <cstring>

// Размеры Core-структур (должны совпадать с types.h)
static constexpr size_t CORE_SEGMENT_SIZE = 3216;
static constexpr size_t CORE_SYNAPSE_SIZE = 1568;
static constexpr size_t CORE_MODIFIER_SIZE = 88;

using namespace biocore_proto;

IpcBridge::IpcBridge() = default;
IpcBridge::~IpcBridge() { disconnect(); }

// ==================== CONNECTION ====================

bool IpcBridge::connect() {
    if (client_.isConnected()) return true;
    return client_.connect(unix_path.c_str(), tcp_host.c_str(), tcp_port);
}

void IpcBridge::disconnect() {
    client_.disconnect();
    network_loaded_ = false;
}

// ==================== HELPERS ====================

bool IpcBridge::sendSimple(uint32_t type) {
    return client_.sendMessage(type, nullptr, 0);
}

bool IpcBridge::sendSimpleRequest(uint32_t type, uint32_t expected_response) {
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(type, nullptr, 0, resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    return resp_type == expected_response;
}

// ==================== NETWORK I/O ====================

bool IpcBridge::loadBion(const char* filename) {
    if (!filename) return false;
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_LOAD_BION, (const uint8_t*)filename, (uint32_t)strlen(filename),
                              resp_type, resp, 30000)) {
        printf("[ipc_bridge] loadBion: request failed\n");
        return false;
    }
    if (resp_type == MSG_ERROR) {
        printf("[ipc_bridge] loadBion: server error\n");
        return false;
    }
    if (resp_type != MSG_LOAD_BION_RESULT) return false;
    if (resp.empty()) return false;
    bool ok = (resp[0] == 1);
    if (ok && resp.size() >= 5) {
        const uint8_t* p = resp.data() + 1;
        num_segments_ = read_u32(p);
        network_loaded_ = true;

        // Запрашиваем NETWORK_INFO для получения num_synapses
        uint32_t ni_type;
        std::vector<uint8_t> ni_resp;
        if (client_.sendRequest(MSG_GET_NETWORK_INFO, nullptr, 0, ni_type, ni_resp, 5000) &&
            ni_type == MSG_NETWORK_INFO && ni_resp.size() >= 16) {
            const uint8_t* np = ni_resp.data();
            (void)read_u32(np); // num_segments (уже есть)
            num_synapses_    = read_u32(np);
            // num_connections_ и num_neurons_ можно тоже сохранить при необходимости
        }
        printf("[ipc_bridge] Loaded network: %u segments, %u synapses\n", num_segments_, num_synapses_);
    }
    return ok;
}

bool IpcBridge::saveBion(const char* filename) {
    if (!filename) return false;
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_SAVE_BION, (const uint8_t*)filename, (uint32_t)strlen(filename),
                             resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    return resp_type == MSG_SAVE_BION_RESULT;
}

void IpcBridge::unloadBion() {
    sendSimpleRequest(MSG_UNLOAD, MSG_UNLOAD_RESULT);
    network_loaded_ = false;
}

// ==================== SIMULATION ====================

bool IpcBridge::startSim(float multiplier, float target_hz) {
    if (multiplier < 0.0f || multiplier > 100.0f) return false;
    if (target_hz < 0.0f || target_hz > 10000.0f) return false;
    uint8_t buf[8];
    uint8_t* p = buf;
    write_f32(p, multiplier);
    write_f32(p, target_hz);
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_START_SIM, buf, 8, resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    if (resp_type != MSG_START_SIM_RESULT) return false;
    return !resp.empty() && resp[0] == 1;
}

bool IpcBridge::stopSim(uint64_t& out_tick) {
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_STOP_SIM, nullptr, 0, resp_type, resp, 5000))
        return false;
    if (resp_type != MSG_STOP_SIM_RESULT) return false;
    if (resp.size() >= 8) {
        const uint8_t* p = resp.data();
        out_tick = read_u64(p);
        return true;
    }
    return false;
}

bool IpcBridge::pauseSim() {
    return sendSimpleRequest(MSG_PAUSE_SIM, MSG_PAUSE_SIM_RESULT);
}

bool IpcBridge::stepSim(uint32_t num_ticks, uint64_t* out_tick) {
    if (num_ticks == 0 || num_ticks > 1000000) return false;
    uint8_t buf[4];
    uint8_t* p = buf;
    write_u32(p, num_ticks);
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_STEP_SIM, buf, 4, resp_type, resp, 5000))
        return false;
    if (resp_type != MSG_STEP_SIM_RESULT) return false;
    if (out_tick && resp.size() >= 8) {
        const uint8_t* p2 = resp.data();
        *out_tick = read_u64(p2);
    }
    return true;
}

bool IpcBridge::setSpeed(float multiplier, float target_hz) {
    uint8_t buf[8];
    uint8_t* p = buf;
    write_f32(p, multiplier);
    write_f32(p, target_hz);
    return sendSimpleRequest(MSG_SET_SPEED, MSG_SET_SPEED_RESULT);
}

bool IpcBridge::setBackend(bool gpu) {
    uint8_t buf[1] = { (uint8_t)(gpu ? 1 : 0) };
    return sendSimpleRequest(MSG_SET_BACKEND, MSG_SET_BACKEND_RESULT);
}

// ==================== STATE STREAMING ====================

bool IpcBridge::subscribeState(uint32_t interval_ticks) {
    uint8_t buf[5];
    uint8_t* p = buf;
    write_u32(p, interval_ticks);
    write_u8(p, 0); // delta disabled by default
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_SUBSCRIBE_STATE, buf, 5, resp_type, resp, 5000))
        return false;
    return resp_type == MSG_SUBSCRIBE_RESULT && !resp.empty() && resp[0] == 1;
}

bool IpcBridge::unsubscribeState() {
    return sendSimpleRequest(MSG_UNSUBSCRIBE_STATE, MSG_UNSUBSCRIBE_RESULT);
}

bool IpcBridge::parseStateFrame(const std::vector<uint8_t>& payload,
                                 std::vector<SegmentSnapshot>& out_segments,
                                 std::vector<SynapseSnapshot>& out_synapses,
                                 uint64_t& out_tick) {
    if (payload.size() < 16) return false;
    const uint8_t* p = payload.data();
    out_tick = read_u64(p);
    uint32_t nseg = read_u32(p);
    uint32_t nsyn = read_u32(p);

    size_t expected = 8 + 4 + 4 + (size_t)nseg * CORE_SEGMENT_SIZE + (size_t)nsyn * CORE_SYNAPSE_SIZE;
    if (payload.size() < expected) return false;

    // Parse segments (raw Core binary → SegmentSnapshot)
    out_segments.resize(nseg);
    for (uint32_t i = 0; i < nseg; i++) {
        const uint8_t* seg = p + i * CORE_SEGMENT_SIZE;
        SegmentSnapshot& snap = out_segments[i];

        snap.id        = *(uint32_t*)(seg + 0);
        snap.neuron_id = *(uint32_t*)(seg + 4);
        snap.position  = {*(float*)(seg + 8), *(float*)(seg + 12), *(float*)(seg + 16)};
        snap.direction = {*(float*)(seg + 20), *(float*)(seg + 24), *(float*)(seg + 28)};
        snap.length    = *(float*)(seg + 32);
        snap.radius     = *(float*)(seg + 36);
        snap.V_m       = (float)*(double*)(seg + 40);

        // intra_ions (double[8], v12)
        for (int j = 0; j < ION_COUNT; j++) snap.intra_ions[j] = (float)*(double*)(seg + 48 + j*8);
        // extra_ions (double[8], v12)
        for (int j = 0; j < ION_COUNT; j++) snap.extra_ions[j] = (float)*(double*)(seg + 112 + j*8);
        // intra_nt (float[15], v12)
        for (int j = 0; j < NT_COUNT; j++) snap.intra_nt[j] = *(float*)(seg + 176 + j*4);
        // neurotransmitter (float[15], v12)
        for (int j = 0; j < NT_COUNT; j++) snap.neurotransmitters[j] = *(float*)(seg + 236 + j*4);

        snap.modifier_count = *(uint8_t*)(seg + 3112);
        snap.type = static_cast<SegmentType>(*(uint8_t*)(seg + 3113));

        // modifiers[32] at offset 296, each 44 bytes
        for (int j = 0; j < snap.modifier_count && j < MAX_MODIFIERS_PER_SEGMENT; j++) {
            const uint8_t* mod = seg + 296 + j * CORE_MODIFIER_SIZE;
            snap.modifiers[j].type    = *(uint8_t*)(mod + 0);
            snap.modifiers[j].density = (float)*(double*)(mod + 8);
            for (int k = 0; k < 8; k++) snap.modifiers[j].state[k] = (float)*(double*)(mod + 16 + k*8);
            snap.modifiers[j].active_vars = *(uint8_t*)(mod + 80);
            snap.modifiers[j].flags       = *(uint8_t*)(mod + 81);
        }

        // tail fields (v12 double-ионы: ATP 1708, temp 1712, I_buffer 1716, transcription 1720)
        snap.ATP_level            = *(float*)(seg + 3116);
        snap.temperature          = *(float*)(seg + 3120);
        snap.I_buffer             = *(float*)(seg + 3124);
        snap.transcription_signal = *(float*)(seg + 3132);
    }

    // Parse synapses
    const uint8_t* syn_start = p + nseg * CORE_SEGMENT_SIZE;
    out_synapses.resize(nsyn);
    for (uint32_t i = 0; i < nsyn; i++) {
        const uint8_t* syn = syn_start + i * CORE_SYNAPSE_SIZE;
        SynapseSnapshot& snap = out_synapses[i];

        snap.id       = *(uint32_t*)(syn + 0);
        snap.pre_id   = *(uint32_t*)(syn + 4);
        snap.post_id  = *(uint32_t*)(syn + 8);
        snap.type     = static_cast<SynapseType>(*(uint8_t*)(syn + 12));
        snap.weight   = *(float*)(syn + 16);
        snap.delay    = *(float*)(syn + 20);
        snap.pre_area = *(float*)(syn + 24);
        snap.post_area = *(float*)(syn + 28);

        // pre_autoreceptors[8] at offset 32
        snap.pre_autoreceptor_count = *(uint8_t*)(syn + 736);
        for (int j = 0; j < snap.pre_autoreceptor_count && j < MAX_PRE_AUTORECEPTORS; j++) {
            const uint8_t* mod = syn + 32 + j * CORE_MODIFIER_SIZE;
            snap.pre_autoreceptors[j].type    = *(uint8_t*)(mod + 0);
            snap.pre_autoreceptors[j].density = (float)*(double*)(mod + 8);
            for (int k = 0; k < 8; k++) snap.pre_autoreceptors[j].state[k] = (float)*(double*)(mod + 16 + k*8);
            snap.pre_autoreceptors[j].active_vars = *(uint8_t*)(mod + 80);
            snap.pre_autoreceptors[j].flags       = *(uint8_t*)(mod + 81);
        }

        // post_receptors[8] at offset 388
        snap.post_receptor_count = *(uint8_t*)(syn + 1444);
        for (int j = 0; j < snap.post_receptor_count && j < MAX_POST_RECEPTORS; j++) {
            const uint8_t* mod = syn + 388 + j * CORE_MODIFIER_SIZE;
            snap.post_receptors[j].type    = *(uint8_t*)(mod + 0);
            snap.post_receptors[j].density = (float)*(double*)(mod + 8);
            for (int k = 0; k < 8; k++) snap.post_receptors[j].state[k] = (float)*(double*)(mod + 16 + k*8);
            snap.post_receptors[j].active_vars = *(uint8_t*)(mod + 80);
            snap.post_receptors[j].flags       = *(uint8_t*)(mod + 81);
        }

        snap.release_probability = *(float*)(syn + 1448);
        snap.release_amount      = *(float*)(syn + 1452);
        // cleft_neurotransmitter[14] at offset 752
        for (int j = 0; j < NT_COUNT; j++) snap.cleft_nt[j] = *(float*)(syn + 752 + j*4);
        snap.facilitation  = *(float*)(syn + 1516);
        snap.depression    = *(float*)(syn + 1520);
        snap.tau_clearance = *(float*)(syn + 1524);
        snap.refractory    = *(uint8_t*)(syn + 1528);
    }

    return true;
}

bool IpcBridge::receiveStateFrame(std::vector<SegmentSnapshot>& out_segments,
                                   std::vector<SynapseSnapshot>& out_synapses,
                                   uint64_t& out_tick, int timeout_ms) {
    uint32_t msg_type;
    std::vector<uint8_t> payload;
    while (client_.recvMessage(msg_type, payload, timeout_ms)) {
        if (msg_type == MSG_STATE_FRAME) {
            return parseStateFrame(payload, out_segments, out_synapses, out_tick);
        }
        // Ignore other push messages
    }
    return false;
}

// ==================== STIMULI ====================

bool IpcBridge::addCurrentStimulus(uint32_t seg_id, float amp_pA, float dur_ms, float delay_ms) {
    if (dur_ms < 0.0f || delay_ms < 0.0f) return false;
    uint8_t buf[16];
    uint8_t* p = buf;
    write_u32(p, seg_id);
    write_f32(p, amp_pA);
    write_f32(p, dur_ms);
    write_f32(p, delay_ms);
    return client_.sendMessage(MSG_ADD_CURRENT_STIMULUS, buf, 16);
}

bool IpcBridge::addVoltageClamp(uint32_t seg_id, float target_mV, uint64_t start_tick, uint64_t end_tick) {
    if (start_tick > end_tick) return false;
    uint8_t buf[24];
    uint8_t* p = buf;
    write_u32(p, seg_id);
    write_f32(p, target_mV);
    write_u64(p, start_tick);
    write_u64(p, end_tick);
    return client_.sendMessage(MSG_ADD_VOLTAGE_CLAMP, buf, 24);
}

bool IpcBridge::addRampStimulus(uint32_t seg_id, float start_pA, float end_pA, uint64_t start_tick, uint64_t end_tick) {
    if (start_tick > end_tick) return false;
    uint8_t buf[28];
    uint8_t* p = buf;
    write_u32(p, seg_id);
    write_f32(p, start_pA);
    write_f32(p, end_pA);
    write_u64(p, start_tick);
    write_u64(p, end_tick);
    return client_.sendMessage(MSG_ADD_RAMP_STIMULUS, buf, 28);
}

bool IpcBridge::addIonInjection(uint32_t seg_id, int ion_idx, float amount, bool extracellular) {
    if (ion_idx < 0 || ion_idx >= ION_COUNT) return false;
    uint8_t buf[13];
    uint8_t* p = buf;
    write_u32(p, seg_id);
    write_i32(p, ion_idx);
    write_f32(p, amount);
    write_u8(p, extracellular ? 1 : 0);
    return client_.sendMessage(MSG_ADD_ION_INJECTION, buf, 13);
}

bool IpcBridge::addLigandInjection(uint32_t seg_id, int nt_idx, float amount, bool intracellular) {
    if (nt_idx < 0 || nt_idx >= NT_COUNT) return false;
    uint8_t buf[13];
    uint8_t* p = buf;
    write_u32(p, seg_id);
    write_i32(p, nt_idx);
    write_f32(p, amount);
    write_u8(p, intracellular ? 1 : 0);
    return client_.sendMessage(MSG_ADD_LIGAND_INJECTION, buf, 13);
}

bool IpcBridge::clearStimuli() {
    return client_.sendMessage(MSG_CLEAR_STIMULI, nullptr, 0);
}

// ==================== CHECKPOINT ====================

bool IpcBridge::saveCheckpoint(const char* filename) {
    if (!filename) return false;
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_SAVE_CHECKPOINT, (const uint8_t*)filename, (uint32_t)strlen(filename),
                             resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    return resp_type == MSG_SAVE_CHECKPOINT_RESULT;
}

bool IpcBridge::loadCheckpoint(const char* filename, uint64_t restore_tick) {
    if (!filename) return false;
    size_t fnlen = strlen(filename);
    std::vector<uint8_t> payload(fnlen + 8);
    memcpy(payload.data(), filename, fnlen);
    uint8_t* p = payload.data() + fnlen;
    write_u64(p, restore_tick);
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_LOAD_CHECKPOINT, payload.data(), (uint32_t)payload.size(),
                             resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    if (resp_type == MSG_LOAD_CHECKPOINT_RESULT) {
        network_loaded_ = true;

        // Запрашиваем NETWORK_INFO для обновления num_segments/synapses после загрузки чекпоинта
        uint32_t ni_type;
        std::vector<uint8_t> ni_resp;
        if (client_.sendRequest(MSG_GET_NETWORK_INFO, nullptr, 0, ni_type, ni_resp, 5000) &&
            ni_type == MSG_NETWORK_INFO && ni_resp.size() >= 16) {
            const uint8_t* np = ni_resp.data();
            num_segments_  = read_u32(np);
            num_synapses_  = read_u32(np);
        }
        return true;
    }
    return false;
}

// ==================== PLUGINS ====================

bool IpcBridge::reloadPlugins(const char* dir_path) {
    if (!dir_path || !dir_path[0]) return false;
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_LOAD_PLUGIN_DIR, (const uint8_t*)dir_path, (uint32_t)strlen(dir_path),
                             resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    return resp_type == MSG_LOAD_PLUGIN_DIR_RESULT;
}

bool IpcBridge::listPlugins(std::vector<PluginInfo>& out) {
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_LIST_PLUGINS, nullptr, 0, resp_type, resp, 5000))
        return false;
    if (resp_type != MSG_LIST_PLUGINS_RESULT) return false;

    const uint8_t* p = resp.data();
    const uint8_t* end = p + resp.size();

    auto readStr = [&]() -> std::string {
        if (p + 2 > end) return "";
        uint16_t slen = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
        p += 2;
        if (p + slen > end) return "";
        std::string s((const char*)p, slen);
        p += slen;
        return s;
    };

    uint32_t count = read_u32(p);
    for (uint32_t i = 0; i < count; i++) {
        PluginInfo pi;
        pi.name = readStr();
        pi.modifier_count = (int)read_u32(p);
        for (int j = 0; j < pi.modifier_count; j++) {
            PluginModInfo mod;
            mod.id = read_u8(p);
            mod.name = readStr();
            mod.category = readStr();
            mod.description = readStr();
            pi.modifiers.push_back(mod);
        }
        out.push_back(pi);
    }
    return true;
}

// ==================== VERSION ====================

IpcBridge::Version IpcBridge::getVersion() {
    Version v = {0, 0, 0};
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (client_.sendRequest(MSG_GET_VERSION, nullptr, 0, resp_type, resp, 5000)) {
        if (resp_type == MSG_VERSION_INFO && resp.size() >= 12) {
            const uint8_t* p = resp.data();
            v.major = read_u32(p);
            v.minor = read_u32(p);
            v.patch = read_u32(p);
        }
    }
    return v;
}

// ==================== CONSOLIDATION ====================

bool IpcBridge::setConsolidationInterval(uint32_t ticks) {
    if (ticks < 10 || ticks > 1000000) return false;
    uint8_t buf[4];
    uint8_t* p = buf;
    write_u32(p, ticks);
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_SET_CONSOLIDATION_INTERVAL, buf, 4, resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    return resp_type == MSG_CONSOLIDATION_INTERVAL_RESULT;
}

bool IpcBridge::getConsolidationStatus(uint32_t& interval, uint32_t& pending, bool& running) {
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_GET_CONSOLIDATION_STATUS, nullptr, 0, resp_type, resp, 5000))
        return false;
    if (resp_type != MSG_CONSOLIDATION_STATUS || resp.size() < 9) return false;
    const uint8_t* p = resp.data();
    interval = read_u32(p);
    pending  = read_u32(p);
    running  = (read_u8(p) == 1);
    return true;
}

bool IpcBridge::getNucleusSnapshot(uint32_t neuron_idx, std::vector<uint8_t>& out_raw) {
    uint8_t buf[4];
    uint8_t* p = buf;
    write_u32(p, neuron_idx);
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_GET_NUCLEUS_SNAPSHOT, buf, 4, resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    if (resp_type != MSG_NUCLEUS_SNAPSHOT) return false;
    out_raw = std::move(resp);
    return true;
}

bool IpcBridge::resetGeneExpression() {
    return sendSimpleRequest(MSG_RESET_GENE_EXPRESSION, MSG_RESET_GENE_EXPRESSION_RESULT);
}

// ==================== MODIFIER INFO ====================

bool IpcBridge::queryModifierInfo(uint8_t mod_type, std::string& out_name,
                                   std::string& out_category, std::string& out_desc) {
    if (mod_type >= MOD_TYPE_COUNT) return false;
    uint8_t buf[1] = {mod_type};
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_QUERY_MODIFIER_INFO, buf, 1, resp_type, resp, 5000))
        return false;
    if (resp_type == MSG_ERROR) return false;
    if (resp_type != MSG_MODIFIER_INFO_RESULT) return false;

    auto readStr = [&](const uint8_t*& q) -> std::string {
        if (q + 2 > resp.data() + resp.size()) return "";
        uint16_t slen = (uint16_t)q[0] | ((uint16_t)q[1] << 8);
        q += 2;
        if (q + slen > resp.data() + resp.size()) return "";
        std::string s((const char*)q, slen);
        q += slen;
        return s;
    };
    const uint8_t* q = resp.data();
    out_name     = readStr(q);
    out_category = readStr(q);
    out_desc     = readStr(q);
    return true;
}

// ==================== SESSION MANAGEMENT ====================

bool IpcBridge::createSession(int gpu_device_index, uint32_t& out_session_id) {
    uint8_t buf[4];
    buf[0] = gpu_device_index & 0xFF;
    buf[1] = (gpu_device_index >> 8) & 0xFF;
    buf[2] = (gpu_device_index >> 16) & 0xFF;
    buf[3] = (gpu_device_index >> 24) & 0xFF;

    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_CREATE_SESSION, buf, 4, resp_type, resp, 5000))
        return false;
    if (resp_type != MSG_CREATE_SESSION_RESULT || resp.size() < 9) return false;

    const uint8_t* p = resp.data();
    uint8_t ok = p[0]; p++;
    out_session_id = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    if (ok) {
        client_.setSessionId(out_session_id);
    }
    return ok == 1;
}

bool IpcBridge::destroySession(uint32_t session_id) {
    if (session_id == 0) return false; // нельзя удалить дефолтную сессию
    uint8_t buf[4];
    buf[0] = session_id & 0xFF;
    buf[1] = (session_id >> 8) & 0xFF;
    buf[2] = (session_id >> 16) & 0xFF;
    buf[3] = (session_id >> 24) & 0xFF;

    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(MSG_DESTROY_SESSION, buf, 4, resp_type, resp, 5000))
        return false;
    if (resp_type != MSG_DESTROY_SESSION_RESULT || resp.empty()) return false;
    if (resp[0] && client_.sessionId() == session_id) {
        client_.setSessionId(0); // вернуться на дефолтную сессию
    }
    return resp[0] == 1;
}

bool IpcBridge::listDevices(std::vector<GpuDeviceInfo>& out_devices) {
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(biocore_proto::MSG_LIST_DEVICES, nullptr, 0, resp_type, resp, 5000))
        return false;
    if (resp_type != biocore_proto::MSG_LIST_DEVICES_RESULT || resp.size() < 4) return false;

    const uint8_t* p = resp.data();
    uint32_t count = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    p += 4;

    out_devices.clear();
    for (uint32_t i = 0; i < count && p + sizeof(GpuDeviceInfo) <= resp.data() + resp.size(); i++) {
        GpuDeviceInfo info;
        memcpy(&info, p, sizeof(info));
        p += sizeof(info);
        out_devices.push_back(info);
    }
    return true;
}

bool IpcBridge::listSessions(std::vector<uint32_t>& out_session_ids) {
    uint32_t resp_type;
    std::vector<uint8_t> resp;
    if (!client_.sendRequest(biocore_proto::MSG_LIST_SESSIONS, nullptr, 0, resp_type, resp, 5000))
        return false;
    if (resp_type != biocore_proto::MSG_LIST_SESSIONS_RESULT || resp.size() < 4) return false;

    const uint8_t* p = resp.data();
    uint32_t count = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    p += 4;

    out_session_ids.clear();
    for (uint32_t i = 0; i < count && p + 4 <= resp.data() + resp.size(); i++) {
        uint32_t sid = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
        p += 4;
        out_session_ids.push_back(sid);
    }
    return true;
}

uint32_t IpcBridge::sessionId() const {
    return client_.sessionId();
}
