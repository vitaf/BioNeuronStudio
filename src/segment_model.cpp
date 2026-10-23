// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// segment_model.cpp — модельная матрица сегмента (без OpenGL/ImGui).
#include "segment_model.h"
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>

namespace SegmentModel {

void Compute(const SegmentSnapshot& seg, float* out_model16, float& out_radius) {
    glm::vec3 a(seg.position.x, seg.position.y, seg.position.z);
    glm::vec3 b(seg.position.x + seg.direction.x * seg.length,
                seg.position.y + seg.direction.y * seg.length,
                seg.position.z + seg.direction.z * seg.length);
    glm::vec3 dir = b - a;
    float len = glm::length(dir);
    if (len < 0.0001f) len = 0.0001f;

    glm::vec3 mid = (a + b) * 0.5f;
    glm::vec3 yAxis(0, 1, 0);
    glm::vec3 ndir = glm::normalize(dir);
    glm::vec3 axis = glm::normalize(glm::cross(yAxis, ndir));
    float angle = acosf(glm::dot(yAxis, ndir));

    float radius = seg.radius;
    glm::mat4 rotScale(1.0f);
    glm::vec3 center = mid;

    if (seg.type == SegmentType::SOMA) {
        rotScale = glm::scale(rotScale, glm::vec3(radius, radius, radius));
        center = a;
        out_radius = 1.0f;
        // ФИКС U11: сохраняем в именованную переменную, не временный объект
        glm::mat4 model = glm::translate(glm::mat4(1.0f), center) * rotScale;
        const float* src = glm::value_ptr(model);
        for (int i = 0; i < 16; i++) out_model16[i] = src[i];
        return;
    }

    if (glm::length(axis) > 0.0001f)
        rotScale = glm::rotate(rotScale, angle, glm::normalize(axis));
    rotScale = glm::scale(rotScale, glm::vec3(1.0f, len, 1.0f));
    out_radius = seg.radius;

    glm::mat4 model = glm::translate(glm::mat4(1.0f), center) * rotScale;
    const float* src = glm::value_ptr(model);
    for (int i = 0; i < 16; i++) out_model16[i] = src[i];
}

} // namespace SegmentModel
