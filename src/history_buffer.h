// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <deque>
#include <string>
#include <fstream>
#include <cstdint>

struct SegmentHistory {
    static constexpr size_t MAX_POINTS = 10000;

    std::deque<float> vm;
    std::deque<float> na;
    std::deque<float> k;
    std::deque<float> ca;
    std::deque<float> cl;
    std::deque<uint32_t> ticks;

    void addDataPoint(uint32_t tick, float V_m,
                      float intra_na, float intra_k,
                      float intra_ca, float intra_cl) {
        ticks.push_back(tick);
        vm.push_back(V_m);
        na.push_back(intra_na);
        k.push_back(intra_k);
        ca.push_back(intra_ca);
        cl.push_back(intra_cl);

        while (ticks.size() > MAX_POINTS) {
            ticks.pop_front();
            vm.pop_front();
            na.pop_front();
            k.pop_front();
            ca.pop_front();
            cl.pop_front();
        }
    }

    void clear() {
        ticks.clear();
        vm.clear();
        na.clear();
        k.clear();
        ca.clear();
        cl.clear();
    }

    bool exportCSV(const std::string& filename) const {
        std::ofstream f(filename);
        if (!f.is_open()) return false;
        f << "Tick,Vm,Na,K,Ca,Cl\n";
        size_t n = ticks.size();
        for (size_t i = 0; i < n; i++) {
            f << ticks[i] << "," << vm[i] << ","
              << na[i] << "," << k[i] << ","
              << ca[i] << "," << cl[i] << "\n";
        }
        return true;
    }
};
