#include "stdafx.h"
#include "Eminence/Saida.h"

#include "Engine/Object/ZzzCharacter.h"
#include "UI/Core/WindowSystem.h"

#include <chrono>
#include <string>

namespace Eminence::Saida
{
namespace
{
constexpr int kSegundos = 5;

struct Pendente
{
    bool ativa = false;
    std::wstring oQue;
    std::function<void()> acao;
    std::chrono::steady_clock::time_point inicio;
    int ultimoAviso = -1;
    bool andavaNoInicio = false;
};

Pendente& Estado()
{
    static Pendente p;
    return p;
}

void Avisar(const std::wstring& texto)
{
    if (g_pSystemLogBox != nullptr)
    {
        g_pSystemLogBox->AddText(texto.c_str(), mu::ui::window::TYPE_ERROR_MESSAGE);
    }
}

void Cancelar()
{
    auto& p = Estado();
    p.ativa = false;
    p.acao = nullptr;
    Avisar(L"Saida cancelada.");
}
} // namespace

void Agendar(const wchar_t* oQue, std::function<void()> acao)
{
    auto& p = Estado();
    if (p.ativa)
    {
        // clicou de novo durante a contagem: cancela
        Cancelar();
        return;
    }
    p.ativa = true;
    p.oQue = oQue;
    p.acao = std::move(acao);
    p.inicio = std::chrono::steady_clock::now();
    p.ultimoAviso = -1;
    p.andavaNoInicio = Hero != nullptr && Hero->Movement;
}

void Atualizar()
{
    auto& p = Estado();
    if (!p.ativa)
    {
        return;
    }

    const bool andando = Hero != nullptr && Hero->Movement;
    if (andando && !p.andavaNoInicio)
    {
        Cancelar();
        return;
    }
    if (!andando)
    {
        p.andavaNoInicio = false;
    }
    if (mu::ui::window::IsPress(VK_ESCAPE))
    {
        Cancelar();
        return;
    }

    const auto passou = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - p.inicio)
                            .count();
    const int falta = kSegundos - static_cast<int>(passou / 1000);
    if (falta <= 0)
    {
        auto acao = std::move(p.acao);
        p.ativa = false;
        p.acao = nullptr;
        if (acao)
        {
            acao();
        }
        return;
    }
    if (falta != p.ultimoAviso)
    {
        p.ultimoAviso = falta;
        Avisar(p.oQue + L" em " + std::to_wstring(falta) + L"... (ande ou aperte ESC para cancelar)");
    }
}
} // namespace Eminence::Saida
