// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// neuroml_export.cpp — экспорт модели Studio в NeuroML v2 (XML)
#include "neuroml_export.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include <map>
#include <set>

// ── Вспомогательные ──────────────────────────────────────────────────────────
static void xml_escape(const std::string& s, std::string& out) {
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default: out += c;
        }
    }
}

// Маппинг типа модификатора → NeuroML ionChannel id
static const char* modifier_to_channel_id(uint16_t type) {
    switch (type) {
        case 0:  return "Nav1.2_channel";     // MOD_AXON_NAV12 (бывш. IONOTROPIC_NAK)
        case 1:  return "Ca_channel";        // MOD_CAV13
        case 2:  return "leak_channel";      // MOD_IONOTROPIC_CL
        case 3:  return "metabotropic_channel";
        case 4:  return "myelin_channel";
        case 5:  return "synaptic_release";
        case 6:  return "physical_sensor";
        case 7:  return "NaK_pump";
        case 8:  return "AMPA_receptor";
        case 9:  return "NMDA_receptor";
        case 10: return "Kainate_receptor";
        case 11: return "GABAA_receptor";
        case 12: return "Glycine_receptor";
        case 13: return "Nicotinic_receptor";
        case 14: return "5HT3_receptor";
        case 15: return "P2X_receptor";
        case 16: return "TRPV1_receptor";
        case 134: return "P2X2_channel";
        case 138: return "NaK_cIN_channel";
        case 139: return "NaK_MN_channel";
        case 140: return "Cav21_channel";
        case 141: return "Nav16_channel";
        case 142: return "Nav12_channel";
        default: return "generic_channel";
    }
}

// Маппинг типа модификатора → NeuroML тип ионного канала
static const char* channel_element_type(uint16_t type) {
    switch (type) {
        case 0: return "ionChannelHH";
        case 1: return "ionChannelHH";
        case 2: return "ionChannelPassive";
        default: return "ionChannelHH";
    }
}

static const char* channel_species(uint16_t type) {
    switch (type) {
        case 0: return "na";   // Na/K
        case 1: return "ca";
        case 2: return "k";    // leak (K)
        case 138: return "na"; // cIN Na/K/A
        case 139: return "na"; // MN/aIN Na/K
        case 140: return "ca"; // Cav2.1
        case 141: return "na"; // Nav1.6
        case 142: return "na"; // Nav1.2
        default: return "nonspecific";
    }
}

// γ (пС) нашего одномолекулярного канала — обратный пересчёт density→condDensity
// (обратная формула импорта: density = G(mS/cm²)·10/γ  ⇔  G = density·γ/10).
static float channel_gamma_ps(uint16_t type) {
    switch (type) {
        case 0:   return 20.8f; // NaK (Nav)
        case 1:   return 25.0f; // Cav1.3 L-type (Ba²⁺ — уточнить)
        case 2:   return 2.5f;  // Cl-leak (CLC-2)
        case 138: return 20.8f; // cIN NaK (Nav)
        case 139: return 20.8f; // MN NaK (Nav)
        case 140: return 15.0f; // Cav2.1 P/Q
        case 141: return 20.7f; // Nav1.6
        case 142: return 20.8f; // Nav1.2
        // ионотропные рецепторы (для expTwoSynapse gbase)
        case 8:   return 8.0f;   // AMPA
        case 9:   return 50.0f;  // NMDA
        case 10:  return 3.0f;   // Kainate
        case 11:  return 28.0f;  // GABAA
        case 12:  return 60.0f;  // Glycine
        case 13:  return 30.0f;  // Nicotinic α4β2
        case 14:  return 2.0f;   // 5HT3
        case 15:  return 15.0f;  // P2X
        case 16:  return 90.0f;  // TRPV1
        case 134: return 15.0f;  // P2X2
        default:  return 10.0f; // placeholder
    }
}

// Экспортируем ли тип в NeuroML ionChannel? (ионотропные каналы — да, каскады/гомеостаз — нет)
static bool is_exportable_modifier_type(uint8_t t) {
    if (t < 80) return true;  // базовые ионотропные + рецепторы
    switch (t) {
        case 134: // P2X2 (ATP-катионный)
        case 138: // cIN Na/K/A
        case 139: // MN/aIN Na/K
        case 140: // Cav2.1 (пресинаптический Ca²⁺)
        case 141: // Nav1.6
        case 142: // Nav1.2
            return true;
        default: return false;
    }
}

// ── Запись XML-контента (fprintf-обёртки) ────────────────────────────────────
struct XmlWriter {
    FILE* f;
    int indent_level = 0;

    void indent() {
        for (int i = 0; i < indent_level; i++) fputs("    ", f);
    }
    void open(const char* tag, const char* attrs = nullptr) {
        indent();
        if (attrs) fprintf(f, "<%s %s>\n", tag, attrs);
        else fprintf(f, "<%s>\n", tag);
        indent_level++;
    }
    void close(const char* tag) {
        indent_level--;
        indent();
        fprintf(f, "</%s>\n", tag);
    }
    void leaf(const char* tag, const char* attrs = nullptr) {
        indent();
        if (attrs) fprintf(f, "<%s %s/>\n", tag, attrs);
        else fprintf(f, "<%s/>\n", tag);
    }
    void text(const char* tag, const char* content) {
        indent();
        fprintf(f, "<%s>%s</%s>\n", tag, content, tag);
    }
};

// Эмитирует один Boltzmann-гейт (m/h/n) с forwardRate/reverseRate (HHSigmoidRate).
// Аппроксимация: наш гейтинг (V½, k, τ) → NeuroML sigmoid rate. GHK→Ohm помечается отдельно.
static void write_sigmoid_gate(XmlWriter& w, const char* id, int instances,
                               float vhalf, float k, float tau_ms) {
    char buf[128];
    snprintf(buf, sizeof(buf), "id=\"%s\" instances=\"%d\"", id, instances);
    w.open("gateHHrates", buf);
    snprintf(buf, sizeof(buf),
             "type=\"HHSigmoidRate\" rate=\"%.4gper_ms\" midpoint=\"%.4gmV\" scale=\"%.4gmV\"",
             1.0f / tau_ms, vhalf, k);
    w.leaf("forwardRate", buf);
    snprintf(buf, sizeof(buf),
             "type=\"HHSigmoidRate\" rate=\"%.4gper_ms\" midpoint=\"%.4gmV\" scale=\"%.4gmV\"",
             1.0f / tau_ms, vhalf, -k);
    w.leaf("reverseRate", buf);
    w.close("gateHHrates");
}

// ── Экспорт ионных каналов ──────────────────────────────────────────────────
static void write_ion_channels(XmlWriter& w, const NetworkModel& model) {
    // Собираем уникальные типы модификаторов
    bool seen[256] = {};
    for (auto& seg : model.segments) {
        for (auto& mod : seg.modifiers) {
            uint8_t t = (uint8_t)mod.type;
            if (is_exportable_modifier_type(t) && mod.density > 0) seen[t] = true;
        }
    }

    for (int t = 0; t < MOD_TYPE_COUNT; t++) {
        if (!seen[t]) continue;
        const char* el_type = channel_element_type((uint16_t)t);
        const char* ch_id = modifier_to_channel_id((uint16_t)t);
        const char* species = channel_species((uint16_t)t);

        float gamma_ps = channel_gamma_ps((uint16_t)t);

        // GHK→Ohm: наш одномолекулярный канал экспортируется как ionChannelHH (Ohm-аппроксимация).
        const char* ghk_note = "GHK single-molecule channel exported as Ohm (ionChannelHH) approximation; gating = Boltzmann(V1/2,k,tau)";

        if (t == 0 || t == 138 || t == 139) { // NaK-подобные: m³h + n⁴
            char buf[256];
            snprintf(buf, sizeof(buf), "id=\"%s\" conductance=\"%.4gpS\" species=\"%s\"", ch_id, gamma_ps, species);
            w.open("ionChannelHH", buf);
            w.text("notes", ghk_note);
            write_sigmoid_gate(w, "m", 3, -30.0f, 6.0f, 0.5f);
            write_sigmoid_gate(w, "h", 1, -60.0f, 6.2f, 8.0f);
            write_sigmoid_gate(w, "n", 4, -53.0f, 15.0f, 5.0f);
            w.close("ionChannelHH");
        } else if (t == 1 || t == 140) { // Ca: m²h
            char buf[256];
            snprintf(buf, sizeof(buf), "id=\"%s\" conductance=\"%.4gpS\" species=\"%s\"", ch_id, gamma_ps, species);
            w.open("ionChannelHH", buf);
            w.text("notes", ghk_note);
            write_sigmoid_gate(w, "m", 2, -35.0f, 7.0f, 2.0f);
            write_sigmoid_gate(w, "h", 1, -52.0f, 6.5f, 100.0f);
            w.close("ionChannelHH");
        } else if (t == 141 || t == 142) { // Nav: m³h (транзиентный Na⁺)
            float vhalf_m = (t == 141) ? -43.0f : -23.0f;   // Nav1.6 vs Nav1.2
            float vhalf_h = (t == 141) ? -72.0f : -63.5f;
            char buf[256];
            snprintf(buf, sizeof(buf), "id=\"%s\" conductance=\"%.4gpS\" species=\"%s\"", ch_id, gamma_ps, species);
            w.open("ionChannelHH", buf);
            w.text("notes", ghk_note);
            write_sigmoid_gate(w, "m", 3, vhalf_m, 6.0f, 0.5f);
            write_sigmoid_gate(w, "h", 1, vhalf_h, 6.2f, 8.0f);
            w.close("ionChannelHH");
        } else {
            // passive / generic
            char buf[256];
            snprintf(buf, sizeof(buf), "id=\"%s\" conductance=\"%.4gpS\" species=\"%s\"",
                     ch_id, gamma_ps, species);
            if (el_type[0] == 'i') {
                w.leaf("ionChannelPassive", buf);
            } else {
                w.leaf(el_type, buf);
            }
        }
    }
}

// ── Экспорт клетки (с морфологией и биофизикой) ─────────────────────────────
static void write_cell(XmlWriter& w, const NetworkModel& model,
                       uint32_t seg_start, uint32_t seg_count, int cell_idx,
                       const char* component_id = nullptr) {
    char buf[512];

    const char* cell_id = component_id ? component_id : "cell_0";
    snprintf(buf, sizeof(buf), "id=\"%s\"", cell_id);
    w.open("cell", buf);

    // morphology
    snprintf(buf, sizeof(buf), "id=\"morph_%d\"", cell_idx);
    w.open("morphology", buf);

    // Строим карту: Studio global seg ID → local seg ID
    std::map<uint32_t, uint32_t> global_to_local;
    for (uint32_t i = seg_start; i < seg_start + seg_count && i < model.segments.size(); i++)
        global_to_local[model.segments[i].id] = i - seg_start;

    for (uint32_t i = seg_start; i < seg_start + seg_count && i < model.segments.size(); i++) {
        auto& seg = model.segments[i];
        uint32_t local_id = i - seg_start;

        // proximal = pos - dir * length/2
        float half_len = seg.length * 0.5f;
        float px = seg.position.x - seg.direction.x * half_len;
        float py = seg.position.y - seg.direction.y * half_len;
        float pz = seg.position.z - seg.direction.z * half_len;
        float dx = seg.position.x + seg.direction.x * half_len;
        float dy = seg.position.y + seg.direction.y * half_len;
        float dz = seg.position.z + seg.direction.z * half_len;

        const char* seg_name;
        switch (seg.type) {
            case SegmentType::SOMA:       seg_name = "soma"; break;
            case SegmentType::AXON:       seg_name = "axon"; break;
            case SegmentType::PRESYNAPSE: seg_name = "bouton"; break;
            case SegmentType::POSTSYNAPSE:seg_name = "postsynapse"; break;
            case SegmentType::NECK:       seg_name = "neck"; break;
            default:                      seg_name = "dendrite"; break;
        }
        float diam = seg.radius * 2.0f;

        snprintf(buf, sizeof(buf), "id=\"%u\" name=\"%s\"", local_id, seg_name);
        w.open("segment", buf);

        snprintf(buf, sizeof(buf), "x=\"%.4g\" y=\"%.4g\" z=\"%.4g\" diameter=\"%.4g\"",
                 px, py, pz, diam);
        w.leaf("proximal", buf);

        snprintf(buf, sizeof(buf), "x=\"%.4g\" y=\"%.4g\" z=\"%.4g\" diameter=\"%.4g\"",
                 dx, dy, dz, diam);
        w.leaf("distal", buf);

        // parent: ищем IntraConnection где этот сегмент — ребёнок
        for (auto& conn : model.connections) {
            if (conn.segment_b == seg.id) {
                auto pit = global_to_local.find(conn.segment_a);
                if (pit != global_to_local.end()) {
                    snprintf(buf, sizeof(buf), "segment=\"%u\"", pit->second);
                    w.leaf("parent", buf);
                }
            }
        }

        w.close("segment");
    }

    // segmentGroup
    w.open("segmentGroup", "id=\"all\"");
    w.leaf("include", "segmentGroup=\"soma_group\"");
    w.leaf("include", "segmentGroup=\"dendrite_group\"");
    w.close("segmentGroup");

    w.open("segmentGroup", "id=\"soma_group\"");
    for (uint32_t i = seg_start; i < seg_start + seg_count && i < model.segments.size(); i++) {
        if (model.segments[i].type == SegmentType::SOMA) {
            snprintf(buf, sizeof(buf), "segment=\"%u\"", i - seg_start);
            w.leaf("member", buf);
        }
    }
    w.close("segmentGroup");

    w.open("segmentGroup", "id=\"dendrite_group\"");
    for (uint32_t i = seg_start; i < seg_start + seg_count && i < model.segments.size(); i++) {
        if (model.segments[i].type != SegmentType::SOMA) {
            snprintf(buf, sizeof(buf), "segment=\"%u\"", i - seg_start);
            w.leaf("member", buf);
        }
    }
    w.close("segmentGroup");

    w.close("morphology");

    // biophysicalProperties
    snprintf(buf, sizeof(buf), "id=\"biophys_%d\"", cell_idx);
    w.open("biophysicalProperties", buf);

    w.open("membraneProperties");

    // initMembPotential
    float init_vm = -65.0f;
    if (seg_start < model.segments.size())
        init_vm = model.segments[seg_start].V_m;
    snprintf(buf, sizeof(buf), "value=\"%.4g mV\"", init_vm);
    w.leaf("initMembPotential", buf);

    w.leaf("specificCapacitance", "value=\"1.0 uF_per_cm2\"");

    // channelDensity для каждого модификатора
    for (uint32_t i = seg_start; i < seg_start + seg_count && i < model.segments.size(); i++) {
        for (auto& mod : model.segments[i].modifiers) {
            if (mod.density <= 0.0f) continue;
            uint8_t t = (uint8_t)mod.type;
            if (!is_exportable_modifier_type(t)) continue; // каскады/гомеостаз — не ионные каналы

            const char* ch_id = modifier_to_channel_id(t);
            float cond_density = mod.density * channel_gamma_ps(t) / 10.0f; // обратный пересчёт: density·γ/10 (mS/cm²)
            snprintf(buf, sizeof(buf),
                     "ionChannel=\"%s\" condDensity=\"%.4g mS_per_cm2\" segmentGroup=\"all\"",
                     ch_id, cond_density);
            w.leaf("channelDensity", buf);
        }
    }

    w.close("membraneProperties");

    w.open("intracellularProperties");
    w.leaf("resistivity", "value=\"0.1 kOhm_cm\"");
    w.close("intracellularProperties");

    w.close("biophysicalProperties");

    w.close("cell");
}

// ── Экспорт сети (network с популяциями и проекциями) ────────────────────────
static void write_network(XmlWriter& w, const NetworkModel& model) {
    if (model.neurons.empty()) return;

    w.open("network", "id=\"net_0\" type=\"networkWithTemperature\" temperature=\"37 degC\"");

    // Группируем нейроны по population_name → список индексов нейронов
    std::map<std::string, std::vector<uint32_t>> pop_groups;
    for (uint32_t n = 0; n < (uint32_t)model.neurons.size(); n++) {
        const char* pn = model.neurons[n].population_name.empty() ? "pop_default" : model.neurons[n].population_name.c_str();
        pop_groups[pn].push_back(n);
    }

    // Выводим <population> с <instance>
    int pop_idx = 0;
    std::map<std::string, int> pop_number; // pop_name → pop index
    for (auto& [pn, nidxs] : pop_groups) {
        pop_number[pn] = pop_idx;
        const auto& first_n = model.neurons[nidxs[0]];
        const char* comp = first_n.component_id.empty() ? "cell_0" : first_n.component_id.c_str();

        char buf[512];
        snprintf(buf, sizeof(buf),
                 "id=\"%s\" component=\"%s\" type=\"populationList\" size=\"%zu\"",
                 pn.c_str(), comp, nidxs.size());
        w.open("population", buf);

        for (auto ni : nidxs) {
            auto& neuron = model.neurons[ni];
            snprintf(buf, sizeof(buf),
                     "id=\"%u\"", neuron.instance_id);
            w.open("instance", buf);
            snprintf(buf, sizeof(buf),
                     "x=\"%.4g\" y=\"%.4g\" z=\"%.4g\"",
                     neuron.instance_location.x, neuron.instance_location.y, neuron.instance_location.z);
            w.leaf("location", buf);
            w.close("instance");
        }

        w.close("population");
        pop_idx++;
    }

    // projections (синапсы)
    if (!model.synapses.empty()) {
        // Группируем синапсы по (pre_pop, post_pop, type) → проекции
        struct ProjKey {
            std::string pre_pop, post_pop;
            bool is_electrical;
            bool operator<(const ProjKey& o) const {
                if (pre_pop != o.pre_pop) return pre_pop < o.pre_pop;
                if (post_pop != o.post_pop) return post_pop < o.post_pop;
                return is_electrical < o.is_electrical;
            }
        };
        std::map<ProjKey, std::vector<const SynapseSnapshot*>> proj_groups;

        for (auto& syn : model.synapses) {
            auto* pre_n = model.find_neuron_for_segment(syn.pre_id);
            auto* post_n = model.find_neuron_for_segment(syn.post_id);
            if (!pre_n || !post_n) continue;

            ProjKey key;
            key.pre_pop = pre_n->population_name.empty() ? "pop_default" : pre_n->population_name;
            key.post_pop = post_n->population_name.empty() ? "pop_default" : post_n->population_name;
            key.is_electrical = (syn.type == SynapseType::ELECTRICAL);
            proj_groups[key].push_back(&syn);
        }

        int syn_def_id = 0;
        int proj_id = 0;
        int conn_counter = 0;

        for (auto& [key, syns] : proj_groups) {
            char syn_def_buf[256], proj_buf[512];
            int syn_n = syn_def_id++;
            int proj_n = proj_id++;

            // Синаптическое определение (обратный пересчёт из наших γ/плотности)
            if (key.is_electrical) {
                snprintf(syn_def_buf, sizeof(syn_def_buf), "id=\"syn_%d\" conductance=\"14pS\"", syn_n); // Cx36 коннексон
                w.leaf("gapJunction", syn_def_buf);
            } else {
                // gbase(nS) = плотность_рецептора · γ · post_area · 1e-3 (обратно импорту).
                float gbase_ns = 1.0f;
                if (!syns.empty() && syns[0]->post_receptor_count > 0) {
                    const auto& r = syns[0]->post_receptors[0];
                    gbase_ns = r.density * channel_gamma_ps((uint16_t)r.type) * syns[0]->post_area * 1e-3f;
                }
                snprintf(syn_def_buf, sizeof(syn_def_buf),
                         "id=\"syn_%d\" gbase=\"%.4gnS\" erev=\"0mV\" tauRise=\"0.5ms\" tauDecay=\"5ms\"", syn_n, gbase_ns);
                w.leaf("expTwoSynapse", syn_def_buf);
            }

            // Проекция
            snprintf(proj_buf, sizeof(proj_buf),
                     "id=\"proj_%d\" presynapticPopulation=\"%s\" postsynapticPopulation=\"%s\" synapse=\"syn_%d\"",
                     proj_n, key.pre_pop.c_str(), key.post_pop.c_str(), syn_n);
            w.open("projection", proj_buf);

            for (auto* syn : syns) {
                auto* pre_n = model.find_neuron_for_segment(syn->pre_id);
                auto* post_n = model.find_neuron_for_segment(syn->post_id);
                if (!pre_n || !post_n) continue;

                // XPath cell references
                char pre_xp[256], post_xp[256];
                snprintf(pre_xp, sizeof(pre_xp), "../%s/%u/%s",
                    pre_n->population_name.empty() ? "pop_default" : pre_n->population_name.c_str(),
                    pre_n->instance_id,
                    pre_n->component_id.empty() ? "cell_0" : pre_n->component_id.c_str());
                snprintf(post_xp, sizeof(post_xp), "../%s/%u/%s",
                    post_n->population_name.empty() ? "pop_default" : post_n->population_name.c_str(),
                    post_n->instance_id,
                    post_n->component_id.empty() ? "cell_0" : post_n->component_id.c_str());

                // Локальные segment ID внутри клетки
                uint32_t pre_local = syn->pre_id - pre_n->segment_start;
                uint32_t post_local = syn->post_id - post_n->segment_start;

                char conn_buf[1024];
                snprintf(conn_buf, sizeof(conn_buf),
                         "id=\"%d\" preCellId=\"%s\" postCellId=\"%s\" "
                         "preSegmentId=\"%u\" postSegmentId=\"%u\" "
                         "weight=\"%.4g\" delay=\"%.4g ms\"",
                         conn_counter++, pre_xp, post_xp,
                         pre_local, post_local,
                         syn->weight, syn->delay);

                if (key.is_electrical)
                    w.leaf("electricalConnection", conn_buf);
                else
                    w.leaf("connectionWD", conn_buf);
            }

            w.close("projection");
        }
    }

    w.close("network");
}

// ── Публичная функция ────────────────────────────────────────────────────────
bool ExportNeuroML(const NetworkModel& model, const char* filename, std::string& err) {
    if (!filename || !filename[0]) {
        err = "Не указано имя файла";
        return false;
    }
    if (model.segments.empty()) {
        err = "Модель не содержит сегментов";
        return false;
    }

    FILE* f = fopen(filename, "w");
    if (!f) {
        err = "Не удалось создать файл для записи";
        return false;
    }

    XmlWriter w;
    w.f = f;

    // XML header
    fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", f);
    fputs("<neuroml xmlns=\"http://www.neuroml.org/schema/neuroml2\"\n", f);
    fputs("         xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n", f);
    fputs("         xsi:schemaLocation=\"http://www.neuroml.org/schema/neuroml2", f);
    fputs(" http://www.neuroml.org/schema/neuroml2/neuroml2.xsd\"\n", f);
    fputs("         id=\"BioNeuronStudio_export\">\n", f);
    w.indent_level = 1;

    // Ion channels
    write_ion_channels(w, model);

    // Cells — одна клетка на уникальный component_id
    if (!model.neurons.empty()) {
        std::set<std::string> written_components;
        for (size_t n = 0; n < model.neurons.size(); n++) {
            const auto& ni = model.neurons[n];
            std::string comp = ni.component_id.empty() ? "cell_0" : ni.component_id;
            if (written_components.count(comp)) continue; // уже вывели этот шаблон
            written_components.insert(comp);
            write_cell(w, model, ni.segment_start, ni.segment_count, (int)n, comp.c_str());
        }
    } else {
        // Нет NeuronInfo — создаём одну клетку со всеми сегментами
        write_cell(w, model, 0, (uint32_t)model.segments.size(), 0);
    }

    // Network
    write_network(w, model);

    fputs("</neuroml>\n", f);
    fclose(f);
    return true;
}

// ── Разбитый экспорт: сеть + клетки + каналы ────────────────────────────────
bool ExportNeuroMLSplit(const NetworkModel& model, const char* base_name, std::string& err) {
    if (!base_name || !base_name[0]) { err = "Не указано базовое имя"; return false; }
    if (model.segments.empty()) { err = "Модель не содержит сегментов"; return false; }

    char path_cell[512], path_chan[512], path_net[512];
    snprintf(path_cell, sizeof(path_cell), "%s.cell.nml", base_name);
    snprintf(path_chan, sizeof(path_chan), "%s.chan.nml", base_name);
    snprintf(path_net,  sizeof(path_net),  "%s.net.nml",  base_name);

    // 1. Файл каналов
    {
        FILE* f = fopen(path_chan, "w");
        if (!f) { err = "Не удалось создать файл каналов"; return false; }
        XmlWriter w; w.f = f;
        fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", f);
        fputs("<neuroml xmlns=\"http://www.neuroml.org/schema/neuroml2\"\n", f);
        fputs("         xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n", f);
        fputs("         xsi:schemaLocation=\"http://www.neuroml.org/schema/neuroml2", f);
        fputs(" http://www.neuroml.org/schema/neuroml2/neuroml2.xsd\"\n", f);
        fputs("         id=\"channels\">\n", f);
        w.indent_level = 1;
        write_ion_channels(w, model);
        fputs("</neuroml>\n", f);
        fclose(f);
    }

    // 2. Файл клеток
    {
        FILE* f = fopen(path_cell, "w");
        if (!f) { err = "Не удалось создать файл клеток"; return false; }
        XmlWriter w; w.f = f;
        fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", f);
        fputs("<neuroml xmlns=\"http://www.neuroml.org/schema/neuroml2\"\n", f);
        fputs("         xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n", f);
        fputs("         xsi:schemaLocation=\"http://www.neuroml.org/schema/neuroml2", f);
        fputs(" http://www.neuroml.org/schema/neuroml2/neuroml2.xsd\"\n", f);
        fputs("         id=\"cells\">\n", f);
        w.indent_level = 1;

        std::set<std::string> written;
        if (!model.neurons.empty()) {
            for (size_t n = 0; n < model.neurons.size(); n++) {
                const auto& ni = model.neurons[n];
                std::string comp = ni.component_id.empty() ? "cell_0" : ni.component_id;
                if (written.count(comp)) continue;
                written.insert(comp);
                write_cell(w, model, ni.segment_start, ni.segment_count, (int)n, comp.c_str());
            }
        } else {
            write_cell(w, model, 0, (uint32_t)model.segments.size(), 0);
        }

        fputs("</neuroml>\n", f);
        fclose(f);
    }

    // 3. Файл сети (главный, с include)
    {
        FILE* f = fopen(path_net, "w");
        if (!f) { err = "Не удалось создать файл сети"; return false; }
        XmlWriter w; w.f = f;
        fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", f);
        fputs("<neuroml xmlns=\"http://www.neuroml.org/schema/neuroml2\"\n", f);
        fputs("         xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n", f);
        fputs("         xsi:schemaLocation=\"http://www.neuroml.org/schema/neuroml2", f);
        fputs(" http://www.neuroml.org/schema/neuroml2/neuroml2.xsd\"\n", f);
        fputs("         id=\"network\">\n", f);
        w.indent_level = 1;

        // <include> ссылки — буфер должен вмещать path (512) + "href=\"\"" (7)
        char inc_buf[1024];
        snprintf(inc_buf, sizeof(inc_buf), "href=\"%s\"", path_chan);
        w.leaf("include", inc_buf);
        snprintf(inc_buf, sizeof(inc_buf), "href=\"%s\"", path_cell);
        w.leaf("include", inc_buf);

        // Сеть
        write_network(w, model);

        fputs("</neuroml>\n", f);
        fclose(f);
    }

    return true;
}
