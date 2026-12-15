#pragma once

#include <RmlUi/Core/Types.h>

#include <vector>

namespace mu::ui::window
{
// Uma casa da roleta (Eminence), ja formatada pelo C++. O item em 3D e desenhado por cima,
// na caixa .rl-item-box da casa.
struct EminenceRoletaCasaRow
{
    Rml::String nome;
    Rml::String chance;
    bool ganho = false; // ja saiu nesta temporada
    bool luz = false;   // a luz da roda esta nesta casa
    bool premio = false; // a roda parou aqui
    bool vazio = false; // nada para a classe (vira joia)
    float x = 0.f;      // posicao na roda, px de referencia dentro de #rl_roda
    float y = 0.f;

    bool operator==(const EminenceRoletaCasaRow&) const = default;
};

struct EminenceRoletaRmlModel
{
    float textPx = 0.f;
    Rml::String temporada;
    Rml::String sub;
    Rml::String saldo;
    Rml::String resultado;
    bool girando = false;
    bool pronto = false;
    std::vector<EminenceRoletaCasaRow> casas;
};
} // namespace mu::ui::window
