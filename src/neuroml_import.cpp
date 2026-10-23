// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// neuroml_import.cpp — рекурсивно-нисходящий XML-парсер NeuroML v2
// v2: поддержка <include>, <population>/<instance>, XPath-ссылок в <connection>
#include "neuroml_import.h"
#include "compartment_modifiers.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <map>
#include <string>
#include <set>

// ── Лёгкий XML-парсер ──────────────────────────────────────────────────────
struct XmlAttr {
    std::string name;
    std::string value;
};

struct XmlNode {
    std::string tag;
    std::string text;
    std::vector<XmlAttr> attrs;
    std::vector<XmlNode> children;
};

// Найти атрибут по имени
static std::string xml_attr(const XmlNode& n, const char* name, const char* def = "") {
    for (const auto& a : n.attrs)
        if (a.name == name) return a.value;
    return def;
}

static float xml_attr_float(const XmlNode& n, const char* name, float def = 0.0f) {
    std::string v = xml_attr(n, name);
    if (v.empty()) return def;
    float val = (float)atof(v.c_str());
    // NeuroML volue values in volts → mV (e.g. "-4.69e-2V" → -46.9 mV)
    if (v.find('V') != std::string::npos && v.find('m') == std::string::npos) val *= 1000.0f;
    return val;
}

// Вырезать подстроку между begin и end (не включая)
static std::string xml_cut(const std::string& s, size_t begin, size_t end) {
    if (begin >= s.size() || end <= begin) return "";
    return s.substr(begin, end - begin);
}

// Обрезать пробелы
static std::string xml_trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\n' || s[b] == '\r')) b++;
    while (e > b && (s[e-1] == ' ' || s[e-1] == '\t' || s[e-1] == '\n' || s[e-1] == '\r')) e--;
    return s.substr(b, e - b);
}

// Рекурсивный парсер XML: <tag attr="val">...</tag> или <tag/>
static bool xml_parse(const std::string& src, size_t& pos, XmlNode& node) {
    // Пропускаем текст до тега
    while (pos < src.size() && src[pos] != '<') pos++;
    if (pos >= src.size()) return false;

    // Закрывающий тег — не парсим
    if (pos + 1 < src.size() && src[pos+1] == '/') return false;

    // Начало тега: <tag ...
    size_t tag_start = pos + 1;
    while (tag_start < src.size() && src[tag_start] == ' ') tag_start++;
    size_t tag_end = tag_start;
    while (tag_end < src.size() && src[tag_end] != ' ' && src[tag_end] != '>' && src[tag_end] != '/') tag_end++;
    if (tag_end <= tag_start) return false;

    node.tag = xml_trim(xml_cut(src, tag_start, tag_end));
    if (node.tag.empty() || node.tag[0] == '?' || node.tag[0] == '!') {
        // Пропускаем PI/комментарии/DOCTYPE
        // <!-- comment --> → ищем -->
        if (pos + 3 < src.size() && src[pos] == '<' && src[pos+1] == '!' && src[pos+2] == '-' && src[pos+3] == '-') {
            pos += 4; // skip <!--
            while (pos + 2 < src.size() && !(src[pos] == '-' && src[pos+1] == '-' && src[pos+2] == '>')) pos++;
            if (pos + 2 < src.size()) pos += 3; // skip -->
        }
        // <?xml ...?> → ищем ?>
        else if (pos < src.size() && src[pos] == '<' && node.tag[0] == '?') {
            while (pos < src.size() && src[pos] != '>') pos++;
            if (pos < src.size()) pos++; // skip >
        }
        // <!DOCTYPE ...> или другой PI
        else {
            while (pos < src.size() && src[pos] != '>') pos++;
            if (pos < src.size()) pos++; // skip >
        }
        return xml_parse(src, pos, node);
    }

    // Парсим атрибуты
    pos = tag_end;
    bool self_closing = false;
    while (pos < src.size() && src[pos] != '>') {
        if (src[pos] == '/' && pos + 1 < src.size() && src[pos+1] == '>') {
            self_closing = true;
            pos += 2;
            break;
        }
        // Ищем имя атрибута
        while (pos < src.size() && src[pos] != '=' && src[pos] != '>' && src[pos] != '/') {
            if (src[pos] != ' ' && src[pos] != '\t' && src[pos] != '\n')
                break;
            pos++;
        }
        if (pos >= src.size() || src[pos] == '>' || src[pos] == '/') break;

        size_t aname_start = pos;
        while (pos < src.size() && src[pos] != '=' && src[pos] != ' ' && src[pos] != '>') pos++;
        std::string aname = xml_trim(xml_cut(src, aname_start, pos));
        if (aname.empty()) { pos++; continue; }

        // Пропускаем = и кавычки
        while (pos < src.size() && src[pos] != '"' && src[pos] != '\'') pos++;
        if (pos >= src.size()) break;
        char quote = src[pos++];
        size_t val_start = pos;
        while (pos < src.size() && src[pos] != quote) pos++;
        std::string aval = xml_cut(src, val_start, pos);
        if (pos < src.size()) pos++; // skip closing quote

        node.attrs.push_back({aname, aval});
    }
    if (!self_closing && pos < src.size()) pos++; // skip >

    if (self_closing) return true;

    // Парсим содержимое: children и текст
    while (pos < src.size()) {
        // Проверяем закрывающий тег
        if (src[pos] == '<' && pos + 1 < src.size() && src[pos+1] == '/') {
            size_t close_end = pos + 2;
            while (close_end < src.size() && src[close_end] != '>') close_end++;
            if (close_end < src.size()) {
                pos = close_end + 1; // skip </tag>
            }
            return true;
        }
        // Пробуем дочерний элемент
        XmlNode child;
        size_t saved = pos;
        if (xml_parse(src, pos, child)) {
            node.children.push_back(std::move(child));
            continue;
        }
        // Текст
        pos = saved;
        size_t text_start = pos;
        while (pos < src.size() && src[pos] != '<') pos++;
        std::string txt = xml_trim(xml_cut(src, text_start, pos));
        if (!txt.empty()) {
            if (!node.text.empty()) node.text += " ";
            node.text += txt;
        }
        // Если позиция не продвинулась — принудительно сдвигаемся,
        // чтобы избежать бесконечного цикла на невалидном XML
        if (pos == saved) {
            if (pos < src.size()) pos++;
            else break;
        }
    }
    return true;
}

static bool xml_parse_root(const std::string& src, XmlNode& root) {
    size_t pos = 0;
    // Ищем корневой элемент (пропускаем XML declaration)
    while (pos < src.size()) {
        if (src[pos] == '<' && pos + 1 < src.size() && src[pos+1] != '/' && src[pos+1] != '?' && src[pos+1] != '!') {
            return xml_parse(src, pos, root);
        }
        pos++;
    }
    return false;
}

// Найти первого потомка по имени тега
static const XmlNode* xml_child(const XmlNode& n, const char* tag) {
    for (const auto& c : n.children)
        if (c.tag == tag) return &c;
    return nullptr;
}

// Найти всех потомков по имени тега
static void xml_children(const XmlNode& n, const char* tag, std::vector<const XmlNode*>& out) {
    for (const auto& c : n.children)
        if (c.tag == tag) out.push_back(&c);
}

// ── NeuroML → BION ─────────────────────────────────────────────────────────

// Распарсить значение с единицами: "120 S_per_cm2" → 120.0 (S/cm²→mS/cm²)
static float parse_neuroml_value(const std::string& s, float def = 0.0f) {
    if (s.empty()) return def;
    const char* p = s.c_str();
    char* end = nullptr;
    float v = strtof(p, &end);
    if (end == p) return def;
    std::string unit(end);
    if (unit.find("S_per_cm2") != std::string::npos) v *= 1000.0f; // → mS/cm²
    if (unit.find("mS_per_cm2") != std::string::npos) { /* уже */ }
    if (unit.find("pS") != std::string::npos) v *= 1e-9f;
    if (unit.find("nS") != std::string::npos) v *= 1e-6f;
    if (unit.find("uS") != std::string::npos) v *= 1e-3f;
    if (unit.find("mV") != std::string::npos) { /* уже mV */ }
    if (unit.find("um") != std::string::npos) { /* уже μm */ }
    return v;
}

// Распарсить значение с единицами времени: "5 ms" → 5.0, "0.05s" → 50.0
static float parse_time_ms(const std::string& s, float def = 0.0f) {
    if (s.empty()) return def;
    const char* p = s.c_str();
    char* end = nullptr;
    float v = strtof(p, &end);
    if (end == p) return def;
    std::string unit(end);
    if (unit.find("ms") != std::string::npos) { /* уже ms */ }
    else if (unit.find('s') != std::string::npos) v *= 1000.0f;
    return v;
}

struct NmlSegment {
    int id = 0;
    int parent_id = -1;
    std::string name;
    float px = 0, py = 0, pz = 0;  // proximal
    float dx = 0, dy = 0, dz = 0;  // distal
    float p_diam = 1, d_diam = 1;
};

struct NmlChannel {
    float cond_density = 0;
    std::string id;
    std::string ion_channel;
    std::string segment_group;  // к какой группе сегментов применить ("all" = все)
};

static const XmlNode* find_by_id(const std::vector<XmlNode>& items, const std::string& id) {
    for (const auto& it : items)
        if (xml_attr(it, "id") == id) return &it;
    return nullptr;
}

// ── Новые структуры для include/population/instance ────────────────────────

struct NmlImportContext {
    std::vector<XmlNode> ion_channels;
    std::vector<XmlNode> synapse_defs;
    std::vector<XmlNode> cell_defs;
    std::map<std::string, XmlNode> cell_by_id;
    std::set<std::string> included_files;
    XmlNode main_network;
    bool has_network = false;
};

struct CellTemplate {
    std::string id;
    std::vector<NmlSegment> segments;
    std::vector<std::pair<int, int>> parent_pairs; // child_id → parent_id
    float init_vm = -65.0f;
    std::vector<NmlChannel> channels;
    std::map<std::string, std::set<int>> segment_groups; // group_id → {seg_ids}
};

struct PendingConnection {
    std::string pre_xpath, post_xpath;
    int pre_seg_id = -1, post_seg_id = -1;
    float pre_frac = 0.5f, post_frac = 0.5f;
    float weight = 1.0f, delay = 1.0f;
    std::string synapse_id;
    bool is_electrical = false;
};

// ── Вспомогательные функции ────────────────────────────────────────────────

static std::string dirname_of(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    if (slash == std::string::npos) return ".";
    return path.substr(0, slash);
}

static std::string read_file(const char* filename, std::string& err) {
    FILE* f = fopen(filename, "rb");
    if (!f) { err = "Не удалось открыть файл: " + std::string(filename); return ""; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 100 * 1024 * 1024) { fclose(f); err = "Файл пуст или >100MB"; return ""; }
    std::string src((size_t)sz, '\0');
    fread(&src[0], 1, (size_t)sz, f);
    fclose(f);
    return src;
}

static std::string resolve_include_path(const std::string& base_dir, const std::string& href) {
    if (href.empty()) return "";
    if (href[0] == '/') return href;
    // Пробуем относительно base_dir
    std::string path = base_dir + "/" + href;
    // Если файл существует — возвращаем
    FILE* test = fopen(path.c_str(), "rb");
    if (test) { fclose(test); return path; }
    // Fallback: ../neurons/
    path = base_dir + "/../neurons/" + href;
    test = fopen(path.c_str(), "rb");
    if (test) { fclose(test); return path; }
    // Fallback: ../channels/
    path = base_dir + "/../channels/" + href;
    test = fopen(path.c_str(), "rb");
    if (test) { fclose(test); return path; }
    // Если не нашли — возвращаем базовый путь (ошибка будет при открытии)
    return base_dir + "/" + href;
}

// ── Include resolution ──────────────────────────────────────────────────────

static bool import_nml_file_recursive(const char* filename, const std::string& base_dir,
                                       NmlImportContext& ctx, std::string& err) {
    // Защита от циклических include
    {
        char* rp = realpath(filename, nullptr);
        if (rp) {
            std::string rps(rp);
            free(rp);
            if (ctx.included_files.count(rps)) return true; // уже загружен
            ctx.included_files.insert(rps);
        }
    }

    std::string src = read_file(filename, err);
    if (src.empty()) return false;

    XmlNode root;
    if (!xml_parse_root(src, root)) {
        err = "XML parse failed: " + std::string(filename);
        return false;
    }

    // Принимаем <neuroml>, <network>, или содержит "neuroml" в имени тега
    bool is_neuroml = (root.tag == "neuroml" || root.tag.find("neuroml") != std::string::npos);
    bool is_network = (root.tag == "network");

    if (!is_neuroml && !is_network) {
        err = "Корневой элемент не <neuroml> и не <network>: <" + root.tag + ">";
        return false;
    }

    // Если корень — это <network>, запоминаем как главную сеть
    if (is_network) {
        ctx.main_network = std::move(root);
        ctx.has_network = true;
        return true;
    }

    // <neuroml>: обходим детей
    for (auto& child : root.children) {
        if (child.tag == "include") {
            std::string href = xml_attr(child, "href");
            if (!href.empty()) {
                std::string inc_path = resolve_include_path(base_dir, href);
                import_nml_file_recursive(inc_path.c_str(), dirname_of(inc_path), ctx, err); err.clear(); // include error non-fatal

            }
        }
        else if (child.tag == "ionChannel" || child.tag == "ionChannelHH" || child.tag == "ionChannelPassive")
            ctx.ion_channels.push_back(std::move(child));
        else if (child.tag == "expTwoSynapse" || child.tag == "expOneSynapse" ||
                 child.tag == "gapJunction" || child.tag == "blockingPlasticSynapse" ||
                 child.tag == "poissonFiringSynapse" || child.tag == "alphaCurrSynapse")
            ctx.synapse_defs.push_back(std::move(child));
        else if (child.tag == "cell")
            ctx.cell_defs.push_back(std::move(child));
        else if (child.tag == "network") {
            ctx.main_network = std::move(child);
            ctx.has_network = true;
        }
        // pulseGenerator, spikeGenerator и др. — пока не обрабатываем
    }

    // Строим cell_by_id
    for (auto& c : ctx.cell_defs) {
        std::string cid = xml_attr(c, "id");
        if (!cid.empty() && ctx.cell_by_id.find(cid) == ctx.cell_by_id.end())
            ctx.cell_by_id[cid] = c;
    }

    return true;
}

// ── Парсинг морфологии клетки → CellTemplate ───────────────────────────────

static bool parse_cell_morphology(const XmlNode& cell_xml, CellTemplate& tmpl) {
    tmpl.id = xml_attr(cell_xml, "id");

    const XmlNode* morph = xml_child(cell_xml, "morphology");
    if (!morph) return false;

    std::map<int, NmlSegment> segs;
    for (auto& seg : morph->children) {
        if (seg.tag != "segment") continue;
        NmlSegment ns;
        ns.id = (int)xml_attr_float(seg, "id");
        ns.name = xml_attr(seg, "name");
        ns.p_diam = xml_attr_float(seg, "diameter", 1.0f);
        ns.d_diam = ns.p_diam;

        const XmlNode* prox = xml_child(seg, "proximal");
        const XmlNode* dist = xml_child(seg, "distal");
        if (prox) {
            ns.px = xml_attr_float(*prox, "x");
            ns.py = xml_attr_float(*prox, "y");
            ns.pz = xml_attr_float(*prox, "z");
            ns.p_diam = xml_attr_float(*prox, "diameter", ns.p_diam);
        }
        if (dist) {
            ns.dx = xml_attr_float(*dist, "x");
            ns.dy = xml_attr_float(*dist, "y");
            ns.dz = xml_attr_float(*dist, "z");
            ns.d_diam = xml_attr_float(*dist, "diameter", ns.d_diam);
        }
        // Если нет ни proximal, ни distal — используем diameter как сому (x=0,y=0,z=0→diameter)
        if (!prox && !dist) {
            ns.dx = ns.p_diam; ns.dy = 0; ns.dz = 0;
        }

        const XmlNode* par = xml_child(seg, "parent");
        if (par) ns.parent_id = (int)xml_attr_float(*par, "segment", -1.0f);

        segs[ns.id] = ns;
    }

    if (segs.empty()) return false;

    // Сохраняем сегменты в tmpl
    for (auto& [id, ns] : segs) {
        tmpl.segments.push_back(ns);
        if (ns.parent_id >= 0)
            tmpl.parent_pairs.push_back({id, ns.parent_id});
    }

    // Собираем segmentGroup-ы
    for (auto& sg : morph->children) {
        if (sg.tag != "segmentGroup") continue;
        std::string gid = xml_attr(sg, "id");
        if (gid.empty()) continue;

        std::set<int> members;
        // <member segment="N"/>
        for (auto& m : sg.children) {
            if (m.tag == "member") {
                int sid = (int)xml_attr_float(m, "segment", -1);
                if (sid >= 0) members.insert(sid);
            }
            // <include segmentGroup="OTHER"/> — ссылка на другую группу
            if (m.tag == "include") {
                std::string ref = xml_attr(m, "segmentGroup");
                if (!ref.empty() && tmpl.segment_groups.count(ref))
                    for (int ms : tmpl.segment_groups[ref]) members.insert(ms);
            }
        }
        if (!members.empty()) tmpl.segment_groups[gid] = members;
    }

    // Биофизика
    const XmlNode* bio = xml_child(cell_xml, "biophysicalProperties");
    if (bio) {
        const XmlNode* memb = xml_child(*bio, "membraneProperties");
        if (memb) {
            const XmlNode* imp = xml_child(*memb, "initMembPotential");
            if (imp) tmpl.init_vm = xml_attr_float(*imp, "value", -65.0f);

            std::vector<const XmlNode*> densities;
            xml_children(*memb, "channelDensity", densities);
            for (auto* cd : densities) {
                NmlChannel ch;
                ch.ion_channel = xml_attr(*cd, "ionChannel");
                ch.cond_density = parse_neuroml_value(xml_attr(*cd, "condDensity", "0"));
                ch.id = xml_attr(*cd, "id");
                ch.segment_group = xml_attr(*cd, "segmentGroup", "all");
                if (ch.cond_density > 0.0f) tmpl.channels.push_back(ch);
            }
        }
    }

    return true;
}

// ── Инстанцирование шаблона клетки ─────────────────────────────────────────

static uint32_t instantiate_cell_template(NetworkModel& model, const CellTemplate& tmpl,
                                           Vec3 location_offset, uint32_t neuron_id,
                                           std::map<int, uint32_t>& seg_map,
                                           const std::vector<XmlNode>& ion_channels) {
    seg_map.clear();
    uint32_t count = 0;

    // Создаём сегменты
    for (auto& ns : tmpl.segments) {
        SegmentSnapshot s;
        s.neuron_id = neuron_id;
        s.type = SegmentType::DENDRITE;
        if (ns.name.find("soma") != std::string::npos ||
            ns.name.find("Soma") != std::string::npos ||
            ns.name == "0")
            s.type = SegmentType::SOMA;
        else if (ns.name.find("axon") != std::string::npos ||
                 ns.name.find("Axon") != std::string::npos)
            s.type = SegmentType::AXON;
        else if (ns.name.find("bouton") != std::string::npos ||
                 ns.name.find("Bouton") != std::string::npos ||
                 ns.name.find("presyn") != std::string::npos ||
                 ns.name.find("Presyn") != std::string::npos)
            s.type = SegmentType::PRESYNAPSE;

        s.position = {
            (ns.px + ns.dx) * 0.5f + location_offset.x,
            (ns.py + ns.dy) * 0.5f + location_offset.y,
            (ns.pz + ns.dz) * 0.5f + location_offset.z
        };

        float lx = ns.dx - ns.px;
        float ly = ns.dy - ns.py;
        float lz = ns.dz - ns.pz;
        s.length = sqrtf(lx*lx + ly*ly + lz*lz);
        if (s.length < 0.01f) { s.length = 1.0f; lx = 0; ly = 1; lz = 0; }
        else { lx /= s.length; ly /= s.length; lz /= s.length; }
        s.direction = { lx, ly, lz };

        s.radius = (ns.p_diam + ns.d_diam) * 0.25f;
        if (s.radius < 0.1f) s.radius = 0.1f;

        s.id = model.next_id++;
        s.V_m = tmpl.init_vm;
        DefaultIonConcentrations::fill_all(s);

        model.segments.push_back(s);
        seg_map[ns.id] = s.id;
        count++;
    }

    // Биологическая K+ утечка — ТОЛЬКО на сому (K2P на дендритах создаёт шунт для стимула)
    // NeuroML-модели часто не описывают leak, полагаясь на passive conductance.
    for (uint32_t i = (uint32_t)model.segments.size() - count;
         i < (uint32_t)model.segments.size(); ++i) {
        if (model.segments[i].type == SegmentType::SOMA) {
            model.segments[i].add_modifier(ModifierType::MOD_K2P_LEAK, 0.03f);
            model.segments[i].add_modifier(ModifierType::MOD_KIR_CHANNEL, 0.01f);
        }
    }

    // IntraConnection (parent→child)
    for (auto& [child_id, parent_id] : tmpl.parent_pairs) {
        auto pit = seg_map.find(parent_id);
        auto cit = seg_map.find(child_id);
        if (pit != seg_map.end() && cit != seg_map.end()) {
            IntraConnection conn;
            conn.segment_a = pit->second;
            conn.segment_b = cit->second;
            model.connections.push_back(conn);
        }
    }

    // Post-processing: притянуть первые сегменты к поверхности сомы-сферы
    for (auto& seg : model.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        float sr = seg.radius;
        for (auto& conn : model.connections) {
            uint32_t child_id = 0;
            if (conn.segment_a == seg.id) child_id = conn.segment_b;
            else if (conn.segment_b == seg.id) child_id = conn.segment_a;
            else continue;
            SegmentSnapshot* child = nullptr;
            for (auto& s : model.segments) { if (s.id == child_id) { child = &s; break; } }
            if (!child) continue;

            float dx = child->position.x - seg.position.x;
            float dy = child->position.y - seg.position.y;
            float dz = child->position.z - seg.position.z;
            float dist = sqrtf(dx*dx + dy*dy + dz*dz);

            // Если далеко от поверхности — притягиваем
            if (dist > sr * 2.0f) {
                float tip_x = child->position.x + child->direction.x * child->length;
                float tip_y = child->position.y + child->direction.y * child->length;
                float tip_z = child->position.z + child->direction.z * child->length;

                child->position.x = seg.position.x + (dx / dist) * sr;
                child->position.y = seg.position.y + (dy / dist) * sr;
                child->position.z = seg.position.z + (dz / dist) * sr;

                float ndx = tip_x - child->position.x;
                float ndy = tip_y - child->position.y;
                float ndz = tip_z - child->position.z;
                float nlen = sqrtf(ndx*ndx + ndy*ndy + ndz*ndz);
                if (nlen > 0.001f) {
                    child->direction = {ndx/nlen, ndy/nlen, ndz/nlen};
                    child->length = nlen;
                }
            }
        }
    }

    // Post-processing 2: цепочки — притянуть дочерний сегмент к концу родителя
    for (auto& conn : model.connections) {
        SegmentSnapshot* parent = nullptr;
        SegmentSnapshot* child = nullptr;
        for (auto& s : model.segments) {
            if (s.id == conn.segment_a) parent = &s;
            if (s.id == conn.segment_b) child = &s;
        }
        if (!parent || !child) continue;
        if (parent->type == SegmentType::SOMA || child->type == SegmentType::SOMA) continue;

        float px = parent->position.x + parent->direction.x * parent->length;
        float py = parent->position.y + parent->direction.y * parent->length;
        float pz = parent->position.z + parent->direction.z * parent->length;
        float dx = px - child->position.x;
        float dy = py - child->position.y;
        float dz = pz - child->position.z;
        float gap = sqrtf(dx*dx + dy*dy + dz*dz);

        if (gap > 1.0f) {
            float tip_x = child->position.x + child->direction.x * child->length;
            float tip_y = child->position.y + child->direction.y * child->length;
            float tip_z = child->position.z + child->direction.z * child->length;

            child->position.x = px;
            child->position.y = py;
            child->position.z = pz;

            float ndx = tip_x - px;
            float ndy = tip_y - py;
            float ndz = tip_z - pz;
            float nlen = sqrtf(ndx*ndx + ndy*ndy + ndz*ndz);
            if (nlen > 0.001f) {
                child->direction = {ndx/nlen, ndy/nlen, ndz/nlen};
                child->length = nlen;
            }
        }
    }

    // Модификаторы — теперь с generic-параметрами из NeuroML
    for (auto& ch : tmpl.channels) {
        ModifierType mod_type = ModifierType::MOD_IONOTROPIC_CL;
        float density = 0.0f;  // вычисляется ниже: density = G·10/γ (класс канала)

        // Класс канала по имени иона → наш одномолекулярный GHK-канал (Ohm→GHK, без суррогата).
        if (ch.ion_channel.find("Ca") != std::string::npos ||
            ch.ion_channel.find("ca") != std::string::npos)
            mod_type = ModifierType::MOD_CAV13;
        else if (ch.ion_channel.find("K") != std::string::npos ||
                 ch.ion_channel.find("k") != std::string::npos)
            mod_type = ModifierType::MOD_KV11;
        else if (ch.ion_channel.find("Cl") != std::string::npos ||
                 ch.ion_channel.find("cl") != std::string::npos)
            mod_type = ModifierType::MOD_IONOTROPIC_CL;
        else if (ch.ion_channel.find("Na") != std::string::npos ||
                 ch.ion_channel.find("na") != std::string::npos ||
                 ch.ion_channel.find("HH") != std::string::npos)
            mod_type = ModifierType::MOD_AXON_NAV12;

        // Распознаём новые каналы по имени ionChannel (переопределяет класс)
        if (ch.ion_channel.find("cIN") != std::string::npos)
            mod_type = ModifierType::MOD_AXON_NAV12;
        else if (ch.ion_channel.find("MN") != std::string::npos)
            mod_type = ModifierType::MOD_AXON_NAV12;
        else if (ch.ion_channel.find("Cav21") != std::string::npos ||
                 ch.ion_channel.find("cav21") != std::string::npos)
            mod_type = ModifierType::MOD_CAV21;

        // density = G(mS/cm²)·10/γ(pS) — пересчёт импортированного Ohm-макротока
        // в плотность нашего одномолекулярного канала (без суррогатов).
        float gamma_ps;
        switch (mod_type) {
            case ModifierType::MOD_AXON_NAV12: gamma_ps = 20.8f; break; // Nav1.2 (Ben-Shalom 2017)
            case ModifierType::MOD_KV11:       gamma_ps = 12.0f; break; // Kv1.1 (9–14)
            case ModifierType::MOD_CAV13:      gamma_ps = 25.0f; break; // Cav1.3 L-type (Ba²⁺ — уточнить)
            case ModifierType::MOD_CAV21:      gamma_ps = 15.0f; break; // Cav2.1 P/Q (9–19)
            case ModifierType::MOD_IONOTROPIC_CL:
            default:                           gamma_ps = 2.5f;  break; // CLC-2 Cl-leak
        }
        density = ch.cond_density * 10.0f / gamma_ps;

        // Применяем к сегментам, фильтруя по segmentGroup
        // Плотность каналов масштабируется с радиусом сегмента:
        // тонкие дендриты (r<2) — меньше каналов (~0.4×), толстая сома (r>8) — полная плотность (~1.0×)
        uint32_t seg_start = (uint32_t)model.segments.size() - count;
        for (uint32_t i = seg_start; i < (uint32_t)model.segments.size(); ++i) {
            uint32_t local_id = i - seg_start;
            float r = model.segments[i].radius;
            float density_scale = std::fmin(std::fmax(r / 8.0f, 0.3f), 1.2f);
            float effective_density = density * density_scale;

            // Фильтр по segmentGroup
            if (!ch.segment_group.empty() && ch.segment_group != "all") {
                auto git = tmpl.segment_groups.find(ch.segment_group);
                if (git != tmpl.segment_groups.end()) {
                    if (!git->second.count((int)local_id)) continue;
                }
            }

            model.segments[i].add_modifier(mod_type, effective_density);
        }
    }

    // Добавляем дефолтные модификаторы для всех сегментов.
    // assignCompartmentModifiers добавляет только отсутствующие каналы
    // (насос, Kv7, KCC2), не трогая уже назначенные из <channelDensity>.
    {
        uint32_t seg_start = (uint32_t)model.segments.size() - count;
        for (uint32_t i = seg_start; i < (uint32_t)model.segments.size(); ++i) {
            assignCompartmentModifiers(model.segments[i], model.segments[i].type,
                                       model.segments[i].radius);
        }
    }

    return count;
}

// ── Парсинг XPath-ссылок ────────────────────────────────────────────────────

static bool parse_xpath_cell_ref(const std::string& ref,
                                  std::string& pop_name, uint32_t& inst_id,
                                  std::string& comp_id, bool& is_bracket) {
    auto s = xml_trim(ref);
    if (s.empty()) return false;

    // Пробуем как целое число (legacy)
    char* end = nullptr;
    long val = strtol(s.c_str(), &end, 10);
    if (end == s.c_str() + s.size()) {
        pop_name.clear();
        inst_id = (uint32_t)val;
        comp_id.clear();
        is_bracket = false;
        return true;
    }

    // Должен начинаться с ".."
    if (s.size() < 2 || s[0] != '.' || s[1] != '.') return false;
    s = s.substr(2);

    // Разбиваем по '/'
    std::vector<std::string> parts;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t slash = s.find('/', pos);
        if (slash == std::string::npos) { parts.push_back(s.substr(pos)); break; }
        if (slash > pos) parts.push_back(s.substr(pos, slash - pos)); // пропускаем пустые
        pos = slash + 1;
    }

    // Пропускаем ведущие пустые элементы (если строка начинается с /)
    // ../POP/INST/COMP → parts = ["POP", "INST", "COMP"]
    // ../POP[INST]      → parts = ["POP[INST]"]

    if (parts.size() >= 2) {
        // ../POP/INST/COMPONENT
        pop_name = parts[0];
        inst_id = (uint32_t)strtoul(parts[1].c_str(), nullptr, 10);
        comp_id = (parts.size() >= 3) ? parts[2] : "";
        is_bracket = false;
        return true;
    }

    if (parts.size() == 1) {
        // ../POP[INST]
        auto bracket_pos = parts[0].find('[');
        if (bracket_pos != std::string::npos) {
            pop_name = parts[0].substr(0, bracket_pos);
            auto close = parts[0].find(']', bracket_pos);
            if (close != std::string::npos) {
                inst_id = (uint32_t)strtoul(parts[0].substr(bracket_pos+1, close-bracket_pos-1).c_str(), nullptr, 10);
                is_bracket = true;
                return true;
            }
        }
    }

    return false;
}

static ModifierType guess_receptor_from_synapse_id(const std::string& syn_id) {
    std::string upper;
    for (char c : syn_id) upper += (char)toupper((unsigned char)c);
    if (upper.find(TR("data.modifier.nt_receptor_ampa"))  != std::string::npos) return ModifierType::MOD_NT_RECEPTOR_AMPA;
    if (upper.find(TR("data.modifier.nt_receptor_nmda"))  != std::string::npos) return ModifierType::MOD_NT_RECEPTOR_NMDA;
    if (upper.find("GABAA") != std::string::npos) return ModifierType::MOD_NT_RECEPTOR_GABAA;
    if (upper.find("GABAB") != std::string::npos) return ModifierType::MOD_NT_RECEPTOR_GABAB;
    if (upper.find("5HT")   != std::string::npos) return ModifierType::MOD_NT_RECEPTOR_5HT3;
    if (upper.find("ACH")   != std::string::npos || upper.find("NICOTINIC") != std::string::npos)
        return ModifierType::MOD_NT_RECEPTOR_NICOTINIC;
    return ModifierType::MOD_NT_RECEPTOR_AMPA; // default
}

// ═══════════════════════════════════════════════════════════════════════════
// Главная функция импорта
// ═══════════════════════════════════════════════════════════════════════════

bool ImportNeuroML(const char* filename, NetworkModel& model, std::string& err) {
    std::string base_dir = dirname_of(filename);

    // ── Фаза 1: рекурсивная загрузка всех include ──────────────────────
    NmlImportContext ctx;
    if (!import_nml_file_recursive(filename, base_dir, ctx, err))
        return false;

    // ── Фаза 2: сбор шаблонов клеток ───────────────────────────────────
    std::map<std::string, CellTemplate> templates;
    for (auto& cell_xml : ctx.cell_defs) {
        CellTemplate tmpl;
        if (parse_cell_morphology(cell_xml, tmpl))
            templates[tmpl.id] = tmpl;
    }

    // Если нет шаблонов с морфологией, но есть cell_defs — пробуем найти
    // клетки с вложенной морфологией среди всех детей корня (legacy-формат)
    if (templates.empty() && !ctx.cell_defs.empty()) {
        for (auto& cell_xml : ctx.cell_defs) {
            CellTemplate tmpl;
            if (parse_cell_morphology(cell_xml, tmpl))
                templates[tmpl.id] = tmpl;
        }
    }

    // ── Фаза 3: обработка <network> (если есть) ────────────────────────
    if (ctx.has_network) {
        auto& net = ctx.main_network;
        float net_temp = xml_attr_float(net, "temperature", 37.0f);
        (void)net_temp; // пока не используем

        // instance_map: pop_name → instance_id → neuron_idx
        std::map<std::string, std::map<uint32_t, uint32_t>> instance_map;
        uint32_t neuron_counter = 0;

        // Обработка <population>
        for (auto& child : net.children) {
            if (child.tag != "population") continue;

            std::string pop_name = xml_attr(child, "id");
            std::string component = xml_attr(child, "component");
            uint32_t pop_size = (uint32_t)xml_attr_float(child, "size", 0);

            // Ищем шаблон клетки
            auto tit = templates.find(component);
            if (tit == templates.end()) continue; // абстрактная клетка без морфологии — пропускаем

            // Ищем <instance>
            std::vector<const XmlNode*> instances;
            xml_children(child, "instance", instances);

            // Если инстансов нет, но size > 0 — создаём фиктивные
            if (instances.empty() && pop_size > 0) {
                for (uint32_t i = 0; i < pop_size; ++i) {
                    NeuronInfo ni;
                    ni.id = ++neuron_counter;
                    ni.segment_start = (uint32_t)model.segments.size();
                    ni.instance_id = i;
                    ni.population_name = pop_name;
                    ni.component_id = component;
                    ni.name = pop_name + "_" + std::to_string(i);

                    std::map<int, uint32_t> smap;
                    uint32_t nseg = instantiate_cell_template(model, tit->second, {0, 0, 0}, ni.id, smap, ctx.ion_channels);
                    ni.segment_count = nseg;
                    if (nseg > 0) {
                        for (uint32_t s = 0; s < nseg; s++) {
                            if (model.segments[ni.segment_start + s].type == SegmentType::SOMA) {
                                ni.soma_index = s;
                                break;
                            }
                        }
                    }

                    model.neurons.push_back(ni);
                    instance_map[pop_name][i] = (uint32_t)model.neurons.size() - 1;
                }
            }

            // Обрабатываем явные <instance>
            for (auto* inst : instances) {
                uint32_t inst_id = (uint32_t)xml_attr_float(*inst, "id", 0);
                // Если id не указан — используем порядковый номер
                if (xml_attr(*inst, "id").empty()) inst_id = (uint32_t)instance_map[pop_name].size();

                Vec3 loc = {0, 0, 0};
                const XmlNode* loc_node = xml_child(*inst, "location");
                if (loc_node) {
                    loc.x = xml_attr_float(*loc_node, "x");
                    loc.y = xml_attr_float(*loc_node, "y");
                    loc.z = xml_attr_float(*loc_node, "z");
                }

                NeuronInfo ni;
                ni.id = ++neuron_counter;
                ni.segment_start = (uint32_t)model.segments.size();
                ni.instance_id = inst_id;
                ni.population_name = pop_name;
                ni.component_id = component;
                ni.instance_location = loc;
                ni.name = pop_name + "_" + std::to_string(inst_id);

                std::map<int, uint32_t> smap;
                uint32_t nseg = instantiate_cell_template(model, tit->second, loc, ni.id, smap, ctx.ion_channels);
                ni.segment_count = nseg;
                if (nseg > 0) {
                    for (uint32_t s = 0; s < nseg; s++) {
                        if (model.segments[ni.segment_start + s].type == SegmentType::SOMA) {
                            ni.soma_index = s;
                            break;
                        }
                    }
                }

                model.neurons.push_back(ni);
                instance_map[pop_name][inst_id] = (uint32_t)model.neurons.size() - 1;
            }
        }

        // Строим популяции
        std::map<std::string, std::vector<uint32_t>> pop_groups;
        for (uint32_t i = 0; i < (uint32_t)model.neurons.size(); ++i)
            pop_groups[model.neurons[i].population_name].push_back(i);

        for (auto& [pn, idxs] : pop_groups) {
            if (pn.empty()) continue;
            PopulationInfo pi;
            pi.name = pn;
            pi.size = (uint32_t)idxs.size();
            pi.neuron_start = idxs.front();
            pi.neuron_count = (uint32_t)idxs.size();
            if (!idxs.empty()) pi.component = model.neurons[idxs[0]].component_id;
            model.populations.push_back(pi);
        }

        // Обработка <projection> — deferred через PendingConnection
        std::vector<PendingConnection> pending;

        for (auto& child : net.children) {
            if (child.tag != "projection") continue;

            std::string synapse_id = xml_attr(child, "synapse");
            std::string pre_pop_attr = xml_attr(child, "presynapticPopulation");
            std::string post_pop_attr = xml_attr(child, "postsynapticPopulation");

            std::vector<const XmlNode*> conns;
            xml_children(child, "connection", conns);
            xml_children(child, "connectionWD", conns);
            xml_children(child, "electricalConnection", conns);

            for (auto* c : conns) {
                PendingConnection pc;
                pc.synapse_id = synapse_id;
                pc.is_electrical = (c->tag == "electricalConnection");
                pc.pre_xpath = xml_attr(*c, "preCellId");
                pc.post_xpath = xml_attr(*c, "postCellId");

                // sub-segment targeting
                std::string pre_seg_str = xml_attr(*c, "preSegmentId");
                pc.pre_seg_id = pre_seg_str.empty() ? -1 : (int)strtol(pre_seg_str.c_str(), nullptr, 10);
                std::string post_seg_str = xml_attr(*c, "postSegmentId");
                pc.post_seg_id = post_seg_str.empty() ? -1 : (int)strtol(post_seg_str.c_str(), nullptr, 10);

                pc.pre_frac = xml_attr_float(*c, "preFractionAlong", 0.5f);
                pc.post_frac = xml_attr_float(*c, "postFractionAlong", 0.5f);

                pc.weight = parse_neuroml_value(xml_attr(*c, "weight", "1"));
                pc.delay = parse_time_ms(xml_attr(*c, "delay", "1 ms"));

                pending.push_back(pc);
            }
        }

        // Резолвим pending connections
        for (auto& pc : pending) {
            std::string pre_pop, pre_comp, post_pop, post_comp;
            uint32_t pre_inst = 0, post_inst = 0;
            bool brack;

            if (!parse_xpath_cell_ref(pc.pre_xpath, pre_pop, pre_inst, pre_comp, brack)) continue;
            if (!parse_xpath_cell_ref(pc.post_xpath, post_pop, post_inst, post_comp, brack)) continue;

            int pre_ni = model.find_neuron_in_population(pre_pop, pre_inst);
            int post_ni = model.find_neuron_in_population(post_pop, post_inst);
            if (pre_ni < 0 || post_ni < 0) continue;

            auto& pre_n = model.neurons[pre_ni];
            auto& post_n = model.neurons[post_ni];

            uint32_t global_pre = pre_n.segment_start + (pc.pre_seg_id >= 0 ? (uint32_t)pc.pre_seg_id : 0);
            uint32_t global_post = post_n.segment_start + (pc.post_seg_id >= 0 ? (uint32_t)pc.post_seg_id : 0);

            SynapseSnapshot syn;
            syn.pre_id = global_pre;
            syn.post_id = global_post;
            syn.type = pc.is_electrical ? SynapseType::ELECTRICAL : SynapseType::CHEMICAL;
            syn.weight = pc.weight;
            syn.delay = (pc.delay > 0) ? pc.delay : 1.0f;

            auto* pre_seg = model.find_segment(syn.pre_id);
            auto* post_seg = model.find_segment(syn.post_id);
            if (pre_seg) syn.pre_pos = pre_seg->position;
            if (post_seg) syn.post_pos = post_seg->position;

            // Постсинаптический рецептор: класс по имени синапса → наш GHK-рецептор (без Ohm-суррогата).
            ModifierType receptor_type = guess_receptor_from_synapse_id(pc.synapse_id);
            float receptor_density = 0.8f;

            const XmlNode* syn_def = find_by_id(ctx.synapse_defs, pc.synapse_id);
            if (syn_def) {
                float gbase = parse_neuroml_value(xml_attr(*syn_def, "gbase", "1nS"));
                if (gbase > 0.0f) {
                    // gbase (nS, тотальный) → плотность нашего одномолекулярного рецептора:
                    // density = G_total / (γ · post_area), post_area ≈ 0.1 µm² (шипик).
                    float gamma_ps;
                    switch (receptor_type) {
                        case ModifierType::MOD_NT_RECEPTOR_NMDA: gamma_ps = 50.0f; break;
                        case ModifierType::MOD_NT_RECEPTOR_GABAA: gamma_ps = 28.0f; break;
                        case ModifierType::MOD_NT_RECEPTOR_5HT3: gamma_ps = 2.0f; break;
                        case ModifierType::MOD_NT_RECEPTOR_NICOTINIC: gamma_ps = 30.0f; break;
                        case ModifierType::MOD_NT_RECEPTOR_AMPA:
                        default: gamma_ps = 8.0f; break; // AMPA (GluA2)
                    }
                    receptor_density = gbase * 1e3f / (gamma_ps * 0.1f); // nS→pS, ÷(γ·area)
                }
            }

            if (syn.post_receptor_count < MAX_POST_RECEPTORS) {
                auto& pr = syn.post_receptors[syn.post_receptor_count];
                pr.type = static_cast<uint8_t>(receptor_type);
                pr.density = receptor_density;
                pr.active_vars = 1; // state[0] = r (open fraction)
                syn.post_receptor_count++;
            }

            model.synapses.push_back(syn);
        }
    }
    else {
        // ── Legacy-путь: клетки без <network> ──────────────────────────
        std::map<int, uint32_t> seg_map;
        uint32_t neuron_id = 0;

        for (auto& [tid, tmpl] : templates) {
            neuron_id++;
            NeuronInfo ni;
            ni.id = neuron_id;
            ni.segment_start = (uint32_t)model.segments.size();
            ni.component_id = tid;
            ni.population_name = "pop_" + tid;
            ni.name = tid;

            std::map<int, uint32_t> smap;
            uint32_t nseg = instantiate_cell_template(model, tmpl, {0, 0, 0}, neuron_id, smap, ctx.ion_channels);
            ni.segment_count = nseg;
            if (nseg > 0) {
                for (uint32_t s = 0; s < nseg; s++) {
                    if (model.segments[ni.segment_start + s].type == SegmentType::SOMA) {
                        ni.soma_index = s;
                        break;
                    }
                }
            }

            model.neurons.push_back(ni);

            // Создаём популяцию-по-умолчанию
            PopulationInfo pi;
            pi.name = ni.population_name;
            pi.component = tid;
            pi.size = 1;
            pi.neuron_start = ni.segment_start;
            pi.neuron_count = 1;
            model.populations.push_back(pi);

            // Мёрджим seg_map для синапсов (legacy-формат)
            for (auto& [k, v] : smap) seg_map[k] = v;
        }
    }

    if (model.segments.empty()) {
        err = "Не найдено ни одного сегмента в NeuroML-файле";
        return false;
    }

    model.dirty = true;
    return true;
}
