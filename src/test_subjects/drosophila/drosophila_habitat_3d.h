// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_habitat_3d.h — среда обитания личинки дрозофилы (имитация).
// Личинка ползает по субстрату (агар), ориентируется на свет (фототаксис) и еду
// (дрожжи, хемотаксис/форaging). Чистая логика — тестируется без GL.

#pragma once
#include <glm/glm.hpp>
#include <vector>

class DrosophilaHabitat3D {
public:
    // Свет (фототаксис)
    glm::vec3 light_pos       = {0.0f, 50.0f, 100.0f};
    float     light_intensity = 1.0f;

    // Субстрат (агар): поверхность y = 0
    float substrate_size = 200.0f;

    // Еда (дрожжевые пятна) — хемотаксис / форaging
    struct FoodPatch { glm::vec3 pos; float radius = 10.0f; };
    std::vector<FoodPatch> food;
    void AddFood(const glm::vec3& pos, float radius = 10.0f) { food.push_back({pos, radius}); }

    // Интенсивность света в точке (спад ~1/(1+r²), 0..light_intensity).
    float GetLightIntensity(const glm::vec3& pos) const {
        float d2 = glm::dot(pos - light_pos, pos - light_pos);
        return light_intensity / (1.0f + 0.001f * d2);
    }

    // Еда: ближайшее пятно в радиусе (true + дистанция) — для форaging.
    bool QueryFood(const glm::vec3& pos, float& out_distance) const {
        out_distance = 1e9f;
        bool found = false;
        for (const auto& f : food) {
            float d = glm::distance(pos, f.pos);
            if (d <= f.radius && d < out_distance) { out_distance = d; found = true; }
        }
        return found;
    }
};
