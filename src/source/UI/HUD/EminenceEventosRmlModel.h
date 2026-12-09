#pragma once

#include <RmlUi/Core/Types.h>

#include <vector>

namespace mu::ui::window
{
// Uma linha do painel Invasoes & Eventos (Eminence), ja formatada pelo C++.
struct EminenceEventoRow
{
    Rml::String nome;
    Rml::String situacao;  // "ACONTECENDO", "COMEÇA EM", "DESLIGADO", ...
    Rml::String contagem;  // "00:18:42" ou vazio
    Rml::String horarios;
    Rml::String local;
    Rml::String premio;
    bool ativo = false;
    bool apagado = false;  // desligado, fora da temporada ou sem sincronizacao

    bool operator==(const EminenceEventoRow&) const = default;
};

struct EminenceEventosRmlModel
{
    float textPx = 0.f;
    std::vector<EminenceEventoRow> rows;
    int filtro = 0; // 0 todas, 1 invasoes, 2 bosses, 3 eventos
    Rml::String nota;   // sincronizacao / hora do servidor
};
} // namespace mu::ui::window
