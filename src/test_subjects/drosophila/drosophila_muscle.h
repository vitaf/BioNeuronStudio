// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_muscle.h — body-wall мышцы личинки (A1–A8) + перистальтика.
// Личинка дрозофилы ползёт перистальтической волной: сегменты сокращаются
// последовательно от задних (A8/A7) к передним (A1), проталкивая тело вперёд.

#pragma once
#include <vector>
#include <cmath>
#include <cstdint>

namespace Drosophila {

constexpr int LARVA_N_SEGMENTS = 8;   // брюшные сегменты A1–A8

struct BodyWallSegment {
    float contraction = 0.0f;   // 0..1 (0 = расслаблен, 1 = сокращён)
    float mn_act       = 0.0f;  // активация мотонейрона (0..1)
};

// Перистальтическая модель: волна сокращения вдоль A1–A8.
// phase ∈ [0, 2π) — фаза волны; волна движется от задних сегментов к передним.
class Peristalsis {
public:
    void Init(int n = LARVA_N_SEGMENTS) {
        segs_.assign(n, BodyWallSegment{});
        wavelength_ = (float)(2.0 * M_PI / n);
    }

    // Обновить состояние сегментов по фазе волны + скорости ползания.
    void Step(float phase, float crawl_speed) {
        speed_ = crawl_speed;
        phase_ = phase;
        for (int i = 0; i < (int)segs_.size(); i++) {
            // Сегмент сокращён, когда фаза волны совпадает с его позицией вдоль тела.
            float w = cosf(phase - (float)i * wavelength_);
            segs_[i].contraction = (w > 0.0f) ? w : 0.0f;
        }
    }

    // Позиция головы (сегмент A1) при ползании — для проверки движения.
    float head_displacement() const { return head_x_; }
    void advance(float dt) { head_x_ += speed_ * dt; }

    const std::vector<BodyWallSegment>& segments() const { return segs_; }
    int size() const { return (int)segs_.size(); }

private:
    std::vector<BodyWallSegment> segs_;
    float wavelength_ = 0.0f;
    float phase_ = 0.0f;
    float speed_ = 0.0f;
    float head_x_ = 0.0f;
};

}  // namespace Drosophila
