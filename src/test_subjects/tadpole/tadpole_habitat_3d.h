// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_habitat_3d.h — 3D-среда обитания головастика

#pragma once
#include <glm/glm.hpp>
#include <vector>

class TadpoleHabitat3D {
public:
    bool Init();
    void Shutdown();
    void Render(const glm::mat4& view, const glm::mat4& proj);

    // Состояние среды
    glm::vec3 light_pos   = {0, 80, 200};   // источник света
    float light_intensity = 1.0f;
    glm::vec3 touch_pos   = {0, 50, 0};     // зона касания
    float touch_radius    = 20.0f;
    bool   touch_active   = false;

    // Поток воды (lateral line стимул)
    bool   flow_active    = false;
    glm::vec3 flow_dir    = {0, 0, -1};     // по умолчанию: с головы к хвосту
    float flow_velocity   = 0.0f;           // скорость потока (0..1)
    float turbulence      = 0.0f;           // турбулентность (0..1)

    // Вихри (Kármán vortex street от хвоста)
    struct Vortex {
        glm::vec3 pos; float strength; float lifetime;
        Vortex(const glm::vec3& p, float s) : pos(p), strength(s), lifetime(0) {}
    };
    std::vector<Vortex> vortices;
    static constexpr int kMaxVortices = 20;
    void ShedVortex(const glm::vec3& tail_tip, const glm::vec3& tail_vel);
    void UpdateVortices(float dt);
    glm::vec3 GetFlowAt(const glm::vec3& pos) const;

    // Вода: температура и вязкость
    float water_temperature = 20.0f;  // °C (оптимум Xenopus laevis)
    float water_viscosity = 1.0f;     // нормированная (1.0 при 20°C)
    float buoyancy = -0.05f;          // отриц. плавучесть (м/с², тонет без движения)
    float water_turbidity = 0.1f;     // мутность воды (0=кристальная, 1=непроглядная)
    float substrate_friction = 0.8f;  // трение о дно (0..1)

    // Циркадный цикл
    float time_of_day = 8.0f;         // часы (0-24), 8 = утро
    float day_duration = 24.0f;       // длительность цикла в часах
    bool  circadian_enabled = false;
    float GetDaylightIntensity() const; // 0=ночь, 1=полдень

    // Укрытия (растительность/камни)
    struct Shelter {
        glm::vec3 pos; float radius; float opacity; // opacity: 0=прозрачное, 1=полная тень
    };
    std::vector<Shelter> shelters;
    static constexpr int kMaxShelters = 10;
    void AddShelter(const glm::vec3& pos, float radius, float opacity = 0.9f);
    float QueryShelterShadow(const glm::vec3& world_pos) const;
    void UpdateWaterParams();         // пересчёт вязкости из температуры

    // Гравитация (вестибулярный аппарат)
    glm::vec3 gravity = {0, -9.81f, 0};     // м/с² в мировых координатах

    // Границы среды (мягкий барьер)
    struct Bounds { float x_min=-400, x_max=400, y_min=-30, y_max=80, z_min=-400, z_max=400; } bounds;
    // Проверка и коррекция позиции: возвращает true если было столкновение
    bool ClampToBounds(glm::vec3& pos, glm::vec3& contact_point, glm::vec3& contact_normal);

    // Куб воды — визуализация и свойства
    struct CubeConfig {
        bool show = true;           // показывать куб
        float wall_friction = 0.3f; // трение о стенки (0..1)
        int   collision_side = -1;  // сторона столкновения: 0-5 (X±,Y±,Z±), -1=нет
    } cube;

    // Частицы еды
    struct FoodParticle { glm::vec3 pos; glm::vec3 vel; float size; };
    std::vector<FoodParticle> food;
    void AddFood(glm::vec3 pos);
    void UpdateParticles(float dt);
    static constexpr int kMaxFood = 100;

    // Источник звука/вибрации (аудиотаксис)
    struct SoundSource {
        bool active = false;
        glm::vec3 pos = {0, 60, 300};      // позиция источника
        float frequency = 200.0f;           // частота (Гц): <100 → LL, >100 → слух
        float amplitude = 1.0f;            // амплитуда (0..1)
    } sound_source;

    // Преграда для света (тень)
    struct LightBarrier {
        bool active = false;
        glm::vec3 center = {0, 40, 50};
        glm::vec3 normal = {0, 0, -1};  // направление «наружу» от блокирующей стороны
        float width  = 80.0f;
        float height = 80.0f;
        float opacity = 0.8f;  // 0=прозрачная, 1=полностью блокирует
    } barrier;

    // Проверка: заблокирован ли луч из world_pos к light_pos барьером?
    // Возвращает 0 (нет тени) .. opacity (полная тень)
    float IsLineToLightBlocked(const glm::vec3& world_pos) const;

private:
    unsigned int habitat_shader_ = 0;
    unsigned int water_vao_ = 0, water_vbo_ = 0;
    unsigned int food_vao_ = 0, food_vbo_ = 0;
    int water_vert_count_ = 0;
    unsigned int barrier_vao_ = 0, barrier_vbo_ = 0;
};
