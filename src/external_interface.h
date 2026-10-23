// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include "input_output_ports.h"
#include "emulation_base.h"
#include "virtual_retina.h"
#include "virtual_body.h"
#include "chemical_env.h"
#include "test_subjects/tadpole/tadpole_emulation.h"
#include <vector>
#include <memory>

// ── Окно «External Interfaces» ───────────────────────────────────────────
class ExternalInterfaceWindow {
public:
    ExternalInterfaceWindow();

    void Render(NetworkModel& model, float dt);
    void StepEmulations(float dt, NetworkModel* network);
    void RenderAllVisualizations();

    // Доступ к эмуляциям
    VirtualRetina&       retina()  { return retina_; }
    VirtualBody&         body()    { return body_; }
    ChemicalEnvironment& chem()    { return chem_; }
    TadpoleEmulation&    tadpole() { return tadpole_; }

    std::vector<InputPort>  input_ports;
    std::vector<OutputPort> output_ports;

private:
    void RenderInputPortsSection(NetworkModel& model);
    void RenderOutputPortsSection(NetworkModel& model);
    void RenderEmulationsSection();

    VirtualRetina        retina_;
    VirtualBody          body_;
    ChemicalEnvironment  chem_;
    TadpoleEmulation     tadpole_;

    // Временные поля для UI
    int new_input_type_ = 0;
    int new_output_type_ = 0;
    char new_port_name_[64] = "";
};
