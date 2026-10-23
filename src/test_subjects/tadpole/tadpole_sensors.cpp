// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_sensors.cpp — реализация сенсорного слоя головастика

#include "tadpole_sensors.h"
#include "tadpole_body_3d.h"
#include <cmath>
#include <algorithm>

// ── Вспомогательные функции ────────────────────────────────────────────────

std::vector<int> TadpoleSensors::find_neurons_by_dv(NetworkModel* network,
                                                     float dv_min, float dv_max) {
    std::vector<int> result;
    for (int i = 0; i < (int)network->segments.size(); i++) {
        auto& seg = network->segments[i];
        // Только сомы (SOMA) и дендриты (DENDRITE) релевантны для сенсоров
        if (seg.type != SegmentType::SOMA && seg.type != SegmentType::DENDRITE) continue;
        // DV-позиция = Y-координата
        if (seg.position.y >= dv_min && seg.position.y <= dv_max)
            result.push_back(i);
    }
    return result;
}

// ── Тактильный стимул ──────────────────────────────────────────────────────

void TadpoleSensors::apply_tactile(Vec3 world_pos, float intensity,
                                    NetworkModel* network) {
    if (intensity <= 0.0f || !network) return;
    current_tactile_intensity_ = intensity;

    // Ищем RB-нейроны (Y > 85 — дорсальные сенсорные)
    auto rb_indices = find_neurons_by_dv(network, 85.0f, 98.0f);
    if (rb_indices.empty()) {
        // Фоллбек: ищем сегменты с MOD_PHYSICAL_SENSOR
        for (int i = 0; i < (int)network->segments.size(); i++) {
            auto& seg = network->segments[i];
            for (int m = 0; m < (int)seg.modifier_count; m++) {
                if (seg.modifiers[m].mod_type() == ModifierType::MOD_PHYSICAL_SENSOR) {
                    rb_indices.push_back(i);
                    break;
                }
            }
        }
    }

    for (int idx : rb_indices) {
        auto& seg = network->segments[idx];
        float dx = seg.position.x - world_pos.x;
        float dy = seg.position.y - world_pos.y;
        float dz = seg.position.z - world_pos.z;
        float dist = sqrtf(dx*dx + dy*dy + dz*dz);

        if (dist < tactile_radius) {
            float activation = intensity * (1.0f - dist / tactile_radius);
            // Механосенсор: растяжение активирует Piezo1/2 в MOD_PHYSICAL_SENSOR
            seg.length += activation * 2.0f;
            // Прямая деполяризация
            seg.V_m += activation * tactile_vm_shift;
            // Ограничение V_m
            if (seg.V_m > 40.0f) seg.V_m = 40.0f;
        }
    }
}

// ── Световой стимул ────────────────────────────────────────────────────────

void TadpoleSensors::apply_light(Vec3 light_pos, float intensity,
                                  NetworkModel* network) {
    if (intensity <= 0.0f || !network) return;
    current_light_intensity_ = intensity;

    // Ищем пинеальные фоторецепторы (Y > 95 — самые дорсальные, Z > 0 — голова)
    for (int i = 0; i < (int)network->segments.size(); i++) {
        auto& seg = network->segments[i];
        if (seg.position.y < 93.0f || seg.position.z < 50.0f) continue;

        // Проверяем наличие MOD_LIGHT_SENSOR
        bool has_light = false;
        for (int m = 0; m < (int)seg.modifier_count; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_LIGHT_SENSOR) {
                has_light = true;
                // Интенсивность света затухает с квадратом расстояния
                float dx = seg.position.x - light_pos.x;
                float dy = seg.position.y - light_pos.y;
                float dz = seg.position.z - light_pos.z;
                float dist_sq = dx*dx + dy*dy + dz*dz + 1.0f;
                float local_intensity = intensity / (1.0f + light_falloff * dist_sq);

                // Выставляем интенсивность в state[1] фоторецептора
                seg.modifiers[m].state[1] = local_intensity;
                break;
            }
        }

        // Если нет специализированного рецептора — используем температуру как прокси
        if (!has_light) {
            float dx = seg.position.x - light_pos.x;
            float dy = seg.position.y - light_pos.y;
            float dz = seg.position.z - light_pos.z;
            float dist_sq = dx*dx + dy*dy + dz*dz + 1.0f;
            float local_intensity = intensity / (1.0f + light_falloff * dist_sq);
            seg.temperature += local_intensity * 0.1f;
            if (seg.temperature > 40.0f) seg.temperature = 40.0f;
        }
    }
}

// ── Голод ──────────────────────────────────────────────────────────────────

void TadpoleSensors::update_hunger(NetworkModel* network, float dt) {
    if (!network) return;

    // Вычисляем средний ATP_level по всем сегментам
    float total_atp = 0.0f;
    int count = 0;
    for (auto& seg : network->segments) {
        if (seg.type == SegmentType::SOMA) {
            total_atp += seg.ATP_level;
            count++;
        }
    }
    float avg_atp = (count > 0) ? total_atp / (float)count : 0.5f;

    // Нормализуем 0..1 (ATP_level обычно 0..1e-3)
    float atp_norm = avg_atp * 1000.0f;
    if (atp_norm > 1.0f) atp_norm = 1.0f;
    if (atp_norm < 0.0f) atp_norm = 0.0f;

    current_hunger_level_ = 1.0f - atp_norm;

    // Активируем гипоталамические нейроны (Y ~ 45-55, Z > 0 — ростральные)
    for (int i = 0; i < (int)network->segments.size(); i++) {
        auto& seg = network->segments[i];
        if (seg.position.y < 40.0f || seg.position.y > 60.0f) continue;
        if (seg.position.z < 100.0f) continue;  // только ростральные

        bool has_hunger = false;
        for (int m = 0; m < (int)seg.modifier_count; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_HUNGER_SENSOR) {
                has_hunger = true;
                // Голод: увеличиваем ATP_level на сегменте
                // (в реальном ядре MOD_HUNGER_SENSOR сам считает голод по ATP)
                break;
            }
        }

        if (!has_hunger) {
            // Фоллбек: прямая деполяризация при низком ATP
            if (atp_norm < hunger_threshold) {
                float hunger = 1.0f - atp_norm / hunger_threshold;
                seg.V_m += hunger * 5.0f * dt * 0.001f;
                if (seg.V_m > -20.0f) seg.V_m = -20.0f;
            }
        }
    }
}

// ── Водный поток ───────────────────────────────────────────────────────────

void TadpoleSensors::apply_flow(Vec3 flow_dir, float velocity,
                                 NetworkModel* network) {
    if (velocity <= 0.0f || !network) return;

    // Нормализуем направление потока
    float len = sqrtf(flow_dir.x*flow_dir.x + flow_dir.y*flow_dir.y + flow_dir.z*flow_dir.z);
    if (len < 1e-6f) return;
    Vec3 dir = {flow_dir.x/len, flow_dir.y/len, flow_dir.z/len};

    // Поток активирует RB-нейроны вдоль тела пропорционально скорости
    auto rb_indices = find_neurons_by_dv(network, 85.0f, 98.0f);

    for (int idx : rb_indices) {
        auto& seg = network->segments[idx];
        // Проекция потока на ось тела (Z)
        float body_projection = fabsf(dir.z);  // поток вдоль тела
        float activation = velocity * flow_sensitivity * body_projection * 0.01f;

        // Механосенсорный ответ: state[4] PIEZO2 (натяжение/сдвиг потока)
        for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_PIEZO2) {
                seg.modifiers[m].state[4] = fminf(1.0f, seg.modifiers[m].state[4] + activation);
                if (on_set_modifier_state)
                    on_set_modifier_state(seg.id, (uint8_t)ModifierType::MOD_PIEZO2, 4, seg.modifiers[m].state[4]);
                break;
            }
        }
        seg.length += activation;
        seg.V_m += activation * 3.0f;
        if (seg.V_m > 0.0f) seg.V_m = 0.0f;
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Рецептивное касание: запрашивает 3D-тело, активирует соответствующие нейроны
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleSensors::apply_receptive_touch(const glm::vec3& world_pos, float intensity,
    NetworkModel* network, TadpoleBody3D& body)
{
    if (!network) return;
    // Сбрасываем старые активации (затухание)
    for (auto& rec : body.skin_receptors) rec.activation *= 0.8f;

    auto hits = body.QueryTouch(world_pos, intensity);
    for (const auto& hit : hits) {
        // Обновляем активацию рецептора для 3D-визуализации
        if (hit.receptor_idx >= 0 && hit.receptor_idx < (int)body.skin_receptors.size())
            body.skin_receptors[hit.receptor_idx].activation = fminf(1.0f, hit.activation);

        SegmentSnapshot* seg = network->find_segment(hit.seg_id);
        if (!seg) continue;
        for (int m = 0; m < seg->modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
            if (seg->modifiers[m].mod_type() == ModifierType::MOD_PIEZO2) {
                seg->modifiers[m].state[4] = fminf(1.0f, seg->modifiers[m].state[4] + hit.activation);
                if (on_set_modifier_state)
                    on_set_modifier_state(seg->id, (uint8_t)ModifierType::MOD_PIEZO2, 4, seg->modifiers[m].state[4]);
                break;
            }
        }
        seg->V_m += hit.activation * tactile_vm_shift;
        if (seg->V_m > 40.0f) seg->V_m = 40.0f;
        seg->length += hit.activation * 2.0f;
    }
    if (!hits.empty()) current_tactile_intensity_ = intensity;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Рецептивный свет: направленные глаза активируют PINEAL и TECTUM
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleSensors::apply_receptive_light(const glm::vec3& light_pos, float intensity,
    NetworkModel* network, TadpoleBody3D& body, TadpoleHabitat3D* habitat)
{
    if (!network) return;
    float left_act  = body.QueryEye(body.GetLeftEye(), light_pos, intensity);
    float right_act = body.QueryEye(body.GetRightEye(), light_pos, intensity);

    // Физика среды: барьер блокирует свет (не суррогат — occlusion как 1/r² для еды)
    if (habitat && habitat->barrier.active) {
        float left_shadow  = habitat->IsLineToLightBlocked(body.GetPosition() + body.GetLeftEye().local_pos);
        float right_shadow = habitat->IsLineToLightBlocked(body.GetPosition() + body.GetRightEye().local_pos);
        left_act  *= (1.0f - left_shadow);
        right_act *= (1.0f - right_shadow);
    }

    body.eye_activation_left  = left_act;
    body.eye_activation_right = right_act;

    // Мутность воды ослабляет свет (рассеяние)
    if (habitat) {
        float clarity = 1.0f - habitat->water_turbidity;
        left_act *= clarity; right_act *= clarity;
        // Тень от укрытий
        float shelter_shadow = habitat->QueryShelterShadow(body.GetPosition());
        left_act *= (1.0f - shelter_shadow);
        right_act *= (1.0f - shelter_shadow);
    }

    // Активация PINEAL-нейронов
    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y < 95.0f) continue;
        if (seg.position.z < 150.0f) continue;
        for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_LIGHT_SENSOR) {
                float eye_act = (seg.position.x < 0) ? left_act : right_act;
                seg.modifiers[m].state[1] = eye_act;
                break;
            }
        }
    }

    // Активация TECTUM-нейронов (зрительный центр).
    // Адаптация теперь per-cell внутри MOD_PHYSICAL_SENSOR (state[2]=habituation, state[3]=sensitization)
    // — убран глобальный static float суррогат.
    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y < 95.0f || seg.position.y > 105.0f) continue;
        if (seg.position.z < 160.0f) continue;
        float eye_act = (seg.position.x < 0) ? left_act : right_act;
        for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_PHYSICAL_SENSOR) {
                // Записываем сырую активацию в state[1] (интенсивность),
                // MOD_PHYSICAL_SENSOR сам вычислит state[0] с адаптацией
                seg.modifiers[m].state[1] = eye_act;
                break;
            }
        }
    }
    current_light_intensity_ = fmaxf(left_act, right_act);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Боковая линия: поток воды активирует LL-нейроны
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleSensors::apply_lateral_line(const glm::vec3& flow_dir, float velocity,
    NetworkModel* network, TadpoleBody3D& body)
{
    if (!network) return;
    auto result = body.QueryLateralLine(flow_dir, velocity);

    // Активация LL-нейронов: rostral/caudal + left/right асимметрия
    // direction = +1 (каудальный поток) → активируем каудальные LL сильнее
    // direction = -1 (ростральный поток) → активируем ростральные LL сильнее
    // lateral_sign: +1 = поток справа, -1 = поток слева → асимметрия для DS-контура
    float lateral_sign = (flow_dir.x > 0.01f) ? 1.0f : (flow_dir.x < -0.01f) ? -1.0f : 0.0f;
    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y < 77.0f || seg.position.y > 85.0f) continue;

        float act = result.total;
        // Ростро-каудальная асимметрия
        if (result.direction != 0) {
            bool is_rostral = (seg.position.z > 0.0f);
            if ((result.direction > 0 && !is_rostral) || (result.direction < 0 && is_rostral))
                act = result.total * 1.5f;  // усиление downstream нейромастов
            else
                act = result.total * 0.5f;  // ослабление upstream
        }

        // Лево-правая асимметрия (H5: direction-selectivity)
        // При потоке слева (lateral_sign < 0): левые LL усилены, правые ослаблены
        // DS_IN-контур (crossed glycinergic inhibition) дополнительно подавляет контра-LL
        if (lateral_sign != 0.0f) {
            bool is_left = (seg.position.x < 0);
            if ((lateral_sign < 0 && is_left) || (lateral_sign > 0 && !is_left))
                act *= 1.3f;   // ипсилатеральные LL усилены (поток с этой стороны)
            else
                act *= 0.7f;   // контралатеральные LL ослаблены
        }

        for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_TMC1) {
                seg.modifiers[m].state[4] = act;
                if (on_set_modifier_state)
                    on_set_modifier_state(seg.id, (uint8_t)ModifierType::MOD_TMC1, 4, act);
                seg.V_m += act * 5.0f;
                if (seg.V_m > -20.0f) seg.V_m = -20.0f;
                break;
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Слуховой/вибрационный вход: бинауральная модель → AUDITORY_SENSOR
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleSensors::apply_auditory(const glm::vec3& source_pos, float frequency,
                                     float amplitude, NetworkModel* network, TadpoleBody3D& body)
{
    if (!network || amplitude < 0.001f) return;

    auto result = body.QueryAuditory(source_pos, amplitude);

    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        // AUDITORY_SENSOR: y∈[70,90], z∈[230,250]
        if (seg.position.y < 70.0f || seg.position.y > 90.0f) continue;
        if (seg.position.z < 230.0f || seg.position.z > 250.0f) continue;

        bool is_left = seg.position.x < 0;
        float act = is_left ? result.left : result.right;

        for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_VIBRATION_SENSOR) {
                seg.modifiers[m].state[1] = act;          // intensity
                seg.modifiers[m].state[2] = frequency;     // frequency (Hz)
                seg.modifiers[m].state[3] = result.itd;   // ITD для бинауральной локализации
                seg.V_m += act * 5.0f;                    // direct depolarization
                if (seg.V_m > -20.0f) seg.V_m = -20.0f;
                break;
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Вестибулярный вход: гравитация + ускорение → OTOLITH + SEMICIRCULAR
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleSensors::apply_vestibular(const glm::vec3& gravity, const glm::vec3& body_vel,
                                       float heading, float prev_heading, float dt,
                                       NetworkModel* network, TadpoleBody3D& body)
{
    if (!network || dt < 0.0001f) return;

    auto result = body.QueryVestibular(gravity, body_vel, heading, prev_heading, dt);

    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;

        // OTOLITH: DV∈[25,35], Z∈[270,290] — утрикула/саккула (tadpole_develop.cpp:651-654)
        if (seg.position.y >= 25.0f && seg.position.y <= 35.0f &&
            seg.position.z >= 270.0f && seg.position.z <= 290.0f) {
            for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
                if (seg.modifiers[m].mod_type() == ModifierType::MOD_OTOLITH_HAIR_CELL) {
                    bool is_left = seg.position.x < 0;
                    seg.modifiers[m].state[0] = result.pitch;
                    seg.modifiers[m].state[1] = result.roll;
                    seg.modifiers[m].state[2] = result.linear_accel;
                    // direct depolarization proportional to tilt
                    float tilt_mag = sqrtf(result.pitch*result.pitch + result.roll*result.roll);
                    seg.V_m += tilt_mag * 5.0f;
                    if (seg.V_m > -20.0f) seg.V_m = -20.0f;
                    break;
                }
            }
        }

        // SEMICIRCULAR: DV∈[55,65], Z∈[250,270] — горизонтальный канал (tadpole_develop.cpp:666-669)
        if (seg.position.y >= 55.0f && seg.position.y <= 65.0f &&
            seg.position.z >= 250.0f && seg.position.z <= 270.0f) {
            for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
                if (seg.modifiers[m].mod_type() == ModifierType::MOD_SEMICIRCULAR_CUPULA) {
                    seg.modifiers[m].state[0] = result.yaw_rate;
                    seg.V_m += fabsf(result.yaw_rate) * 3.0f;
                    if (seg.V_m > -20.0f) seg.V_m = -20.0f;
                    break;
                }
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Обонятельный вход: градиент аминокислот от еды активирует ORN
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleSensors::apply_olfactory(NetworkModel* network, TadpoleBody3D& body,
                                      const std::vector<TadpoleHabitat3D::FoodParticle>& food,
                                      float swim_phase) {
    if (!network || food.empty()) return;

    // Вычисляем концентрацию отдельно для левой и правой ноздри
    // Клинотаксис: динамическое латеральное смещение ноздрей, модулированное фазой плавания.
    // При ундуляции тела голова качается влево-вправо — это естественное «сканирование» градиента.
    // Амплитуда качания ±40% от базового смещения.
    float conc_left = 0.0f, conc_right = 0.0f;
    const float base_nostril_offset = 3.0f;
    float dynamic_offset = base_nostril_offset * (1.0f + 0.4f * sinf(swim_phase));
    // Берём позицию первого ORN как центр головы по Y/Z (анатомические координаты)
    float head_y = 95.0f, head_z = 200.0f;
    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y < 92.0f || seg.position.y > 103.0f) continue;
        if (seg.position.z < 190.0f) continue;
        head_y = seg.position.y;
        head_z = seg.position.z;
        break;
    }
    // Ноздри в body-local пространстве (анатомические координаты)
    glm::vec3 left_local(-dynamic_offset, head_y, head_z);
    glm::vec3 right_local(dynamic_offset, head_y, head_z);
    // Преобразование local→world: поворот на heading + смещение на позицию тела
    float ch = cosf(body.heading_), sh = sinf(body.heading_);
    glm::vec3 left_rot(sh * left_local.z + ch * left_local.x, left_local.y,
                       ch * left_local.z - sh * left_local.x);
    glm::vec3 right_rot(sh * right_local.z + ch * right_local.x, right_local.y,
                        ch * right_local.z - sh * right_local.x);
    glm::vec3 body_pos = body.GetPosition();
    glm::vec3 left_nostril  = body_pos + left_rot;
    glm::vec3 right_nostril = body_pos + right_rot;
    for (auto& fp : food) {
        float d_left  = glm::length(left_nostril  - fp.pos) + 1.0f;
        float d_right = glm::length(right_nostril - fp.pos) + 1.0f;
        conc_left  += 1.0f / (d_left * d_left);
        conc_right += 1.0f / (d_right * d_right);
    }
    conc_left  = fminf(1.0f, conc_left  * 0.1f);
    conc_right = fminf(1.0f, conc_right * 0.1f);

    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y < 92.0f || seg.position.y > 103.0f) continue;
        if (seg.position.z < 190.0f) continue;
        float conc = (seg.position.x < 0) ? conc_left : conc_right;
        for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_OLFACTORY_RECEPTOR) {
                seg.modifiers[m].state[1] = conc;
                break;
            }
        }
    }
}
