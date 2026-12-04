#include "stdafx.h"
#include "Eminence/Titulos.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Camera/CameraProjection.h"
#include "Camera/CameraState.h"
#include "Render/Text/CUIRenderText.h"
#include <cwchar>
#include <string>
#include <unordered_map>

namespace Eminence::Titulos
{
namespace
{
std::unordered_map<std::wstring, std::wstring>& Lista()
{
    static std::unordered_map<std::wstring, std::wstring> lista;
    return lista;
}
} // namespace

bool TryHandleServerMessage(const wchar_t* text)
{
    static constexpr wchar_t Prefixo[] = L"#EMTT|";
    if (text == nullptr || std::wcsncmp(text, Prefixo, 6) != 0)
    {
        return false;
    }

    auto& lista = Lista();
    lista.clear();
    const wchar_t* p = text + 6;
    while (p != nullptr && *p != L'\0')
    {
        const wchar_t* doisPontos = std::wcschr(p, L':');
        const wchar_t* fim = std::wcschr(p, L';');
        if (doisPontos == nullptr || (fim != nullptr && doisPontos > fim))
        {
            break;
        }
        std::wstring nome(p, doisPontos);
        std::wstring titulo = fim != nullptr ? std::wstring(doisPontos + 1, fim) : std::wstring(doisPontos + 1);
        if (!nome.empty() && !titulo.empty())
        {
            lista[nome] = titulo;
        }
        p = fim != nullptr ? fim + 1 : nullptr;
    }

    return true;
}

void Render()
{
    auto& lista = Lista();
    if (lista.empty() || g_pRenderText == nullptr)
    {
        return;
    }

    for (int i = 0; i < MAX_CHARACTERS_CLIENT; i++)
    {
        const CHARACTER* c = &CharactersClient[i];
        const OBJECT* o = &c->Object;
        if (!o->Live || !o->Visible || o->Alpha <= 0.f || o->Kind != KIND_PLAYER)
        {
            continue;
        }

        const auto it = lista.find(c->ID);
        if (it == lista.end())
        {
            continue;
        }

        vec3_t Position;
        Vector(o->Position[0], o->Position[1], o->Position[2] + o->BoundingBoxMax[2] + 110.f, Position);
        vec3_t transformPos;
        VectorTransform(Position, g_Camera.Matrix, transformPos);
        if (transformPos[2] >= 0)
        {
            continue;
        }

        int x = 0, y = 0;
        CameraProjection::WorldToScreen(g_Camera, Position, &x, &y);
        if (x < -100 || y < -100 || x > (REFERENCE_WIDTH + 100) || y > (REFERENCE_HEIGHT + 100))
        {
            continue;
        }

        std::wstring texto = L"[ " + it->second + L" ]";
        g_pRenderText->SetBgColor(40, 10, 0, 170);
        g_pRenderText->SetTextColor(255, 200, 40, 255);
        g_pRenderText->RenderText(x, y, texto.c_str(), 0, 0, RT3_WRITE_CENTER);
    }
}
} // namespace Eminence::Titulos
