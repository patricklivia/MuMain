#include "stdafx.h"
#include "Eminence/Titulos.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Camera/CameraProjection.h"
#include "Camera/CameraState.h"
#include "Render/Text/CUIRenderText.h"
#include "Render/Effects/ZzzEffect.h"
#include "Render/Textures/ZzzTexture.h"
#include "Render/Textures/ZzzOpenglUtil.h"
#include "Core/Utilities/Random.h"
#include <cmath>
#include <cwchar>
#include <cwctype>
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

// 0 = nenhum, 1 = GM (toda conta GM), 2 = Staff (o MASTER da conta do Patrick)
int TipoEmblema(const CHARACTER* c)
{
    if (c == nullptr || c->Object.Kind != KIND_PLAYER)
        return 0;
    {
        // nome do personagem da Staff, sem diferenciar maiusculas ("Master")
        static const wchar_t* const kStaff = L"MASTER";
        int i = 0;
        while (c->ID[i] != 0 && kStaff[i] != 0 && std::towupper(c->ID[i]) == kStaff[i])
            ++i;
        if (c->ID[i] == 0 && kStaff[i] == 0)
            return 2;
    }
    if (g_isCharacterBuff((&c->Object), eBuff_GMEffect) || c->CtlCode == CTLCODE_20OPERATOR
        || c->CtlCode == CTLCODE_08OPERATOR)
        return 1;
    return 0;
}

namespace
{
// Aura do emblema GM (vermelha e dourada) e Staff (azul e prateada) acima da cabeca.
void SpawnAuraEmblema(const OBJECT* o, int tipo)
{
    auto* dono = const_cast<OBJECT*>(o);
    vec3_t centro, ponto, luz, angle;
    Vector(0.f, 0.f, 0.f, angle);
    VectorCopy(o->Position, centro);
    centro[2] += o->BoundingBoxMax[2] + 40.f;

    const bool staff = tipo == 2;
    const float pulso = 0.8f + 0.2f * static_cast<float>(std::sin(WorldTime * 0.005));
    if (staff)
    {
        Vector(0.25f, 0.5f, 1.f, luz);
    }
    else
    {
        Vector(1.f, 0.25f, 0.1f, luz);
    }
    CreateSprite(BITMAP_LIGHT, centro, 1.4f * pulso, luz, dono);

    // anel de 8 luzes girando em volta da cabeca
    const float giro = static_cast<float>(std::fmod(WorldTime * (staff ? 0.0022 : -0.0026), 6.28318));
    for (int i = 0; i < 8; ++i)
    {
        const float ang = giro + 6.28318f * static_cast<float>(i) / 8.f;
        VectorCopy(centro, ponto);
        ponto[0] += std::cos(ang) * 34.f;
        ponto[1] += std::sin(ang) * 34.f;
        ponto[2] += 6.f * static_cast<float>(std::sin(WorldTime * 0.004 + i));
        if (staff)
        {
            Vector(i % 2 ? 0.8f : 0.3f, i % 2 ? 0.85f : 0.6f, 1.f, luz); // azul e prata
        }
        else
        {
            Vector(1.f, i % 2 ? 0.75f : 0.2f, i % 2 ? 0.25f : 0.1f, luz); // vermelho e ouro
        }
        CreateSprite(BITMAP_LIGHT, ponto, 0.5f * pulso, luz, dono);
        CreateSprite(BITMAP_SHINY + 1, ponto, 0.3f * pulso, luz, dono, static_cast<float>(Random::Rand() % 360));
    }

    // brilhos subindo
    if (rand_fps_check(4))
    {
        VectorCopy(centro, ponto);
        ponto[0] += static_cast<float>(Random::Rand() % 60) - 30.f;
        ponto[1] += static_cast<float>(Random::Rand() % 60) - 30.f;
        ponto[2] -= 30.f;
        if (staff)
        {
            Vector(0.4f, 0.65f, 1.f, luz);
            CreateParticle(BITMAP_SPARK, ponto, angle, luz);
        }
        else
        {
            Vector(1.f, 0.45f, 0.2f, luz);
            CreateParticle(BITMAP_FIRE, ponto, angle, luz, 5, 0.3f);
        }
    }
}
} // namespace

void SpawnCoroa(const CHARACTER* c, const OBJECT* o)
{
    if (c == nullptr || o == nullptr || !o->Live || !o->Visible || o->Kind != KIND_PLAYER || c->Dead > 0)
        return;
    if (const int tipo = TipoEmblema(c); tipo != 0)
        SpawnAuraEmblema(o, tipo);

    auto& lista = Lista();
    if (lista.empty() || lista.find(c->ID) == lista.end())
    {
        return;
    }

    auto* dono = const_cast<OBJECT*>(o);
    vec3_t centro, ponta, luz, angle;
    Vector(0.f, 0.f, 0.f, angle);
    VectorCopy(o->Position, centro);
    centro[2] += o->BoundingBoxMax[2] + 45.f;

    // aro dourado da coroa: brilho largo e suave
    Vector(0.9f, 0.62f, 0.18f, luz);
    CreateSprite(BITMAP_LIGHT, centro, 1.7f, luz, dono);

    // 6 pontas girando devagar, cada uma com uma chama pequena subindo
    const float giro = static_cast<float>(std::fmod(WorldTime * 0.0024, 6.28318));
    const float pulso = 0.85f + 0.15f * static_cast<float>(std::sin(WorldTime * 0.006));
    for (int i = 0; i < 6; ++i)
    {
        const float ang = giro + 6.28318f * static_cast<float>(i) / 6.f;
        VectorCopy(centro, ponta);
        ponta[0] += std::cos(ang) * 30.f;
        ponta[1] += std::sin(ang) * 30.f;
        ponta[2] += (i % 2 == 0) ? 22.f : 2.f; // pontas altas e baixas, como uma coroa
        Vector(1.f, 0.78f, 0.25f, luz);
        CreateSprite(BITMAP_LIGHT, ponta, 0.55f * pulso, luz, dono);
        CreateSprite(BITMAP_SHINY + 1, ponta, 0.35f * pulso, luz, dono, static_cast<float>(Random::Rand() % 360));
        if (rand_fps_check(3))
        {
            Vector(1.f, 0.75f, 0.35f, luz);
            CreateParticle(BITMAP_FIRE, ponta, angle, luz, 5, 0.28f);
        }
    }

    // cometa de luz dando a volta na coroa (com 6 pontas iguais o giro nao aparece)
    const float voltaCometa = static_cast<float>(std::fmod(WorldTime * 0.0038, 6.28318));
    for (int k = 0; k < 6; ++k)
    {
        const float ang = voltaCometa - 0.22f * static_cast<float>(k);
        VectorCopy(centro, ponta);
        ponta[0] += std::cos(ang) * 38.f;
        ponta[1] += std::sin(ang) * 38.f;
        ponta[2] += 10.f;
        const float forca = 1.f - 0.15f * static_cast<float>(k);
        Vector(1.f * forca, 0.55f * forca, 0.12f * forca, luz);
        CreateSprite(BITMAP_LIGHT, ponta, (k == 0 ? 0.9f : 0.6f) * forca, luz, dono);
    }

    // faiscas douradas caindo de vez em quando
    if (rand_fps_check(6))
    {
        VectorCopy(centro, ponta);
        ponta[0] += static_cast<float>(Random::Rand() % 50) - 25.f;
        ponta[1] += static_cast<float>(Random::Rand() % 50) - 25.f;
        Vector(1.f, 0.8f, 0.3f, luz);
        CreateParticle(BITMAP_SPARK, ponta, angle, luz);
    }
}

namespace
{
constexpr int kTexturaRei = BITMAP_INTERFACE_EX_BEGIN + 59;
constexpr int kTexturaGM = BITMAP_INTERFACE_EX_BEGIN + 57;
constexpr int kTexturaStaff = BITMAP_INTERFACE_EX_BEGIN + 58;

// Emblemas GM e Staff (Data/Interface/eminence_gm.ozt e eminence_staff.ozt, 256x256).
bool Emblema(int tipo)
{
    static int estado[3] = {0, 0, 0};
    if (tipo < 1 || tipo > 2)
        return false;
    if (estado[tipo] == 0)
    {
        estado[tipo] = LoadBitmap(tipo == 2 ? L"Interface\\eminence_staff.tga" : L"Interface\\eminence_gm.tga",
                                  tipo == 2 ? kTexturaStaff : kTexturaGM, GL_LINEAR, GL_CLAMP_TO_EDGE, false)
            ? 1
            : -1;
    }
    return estado[tipo] == 1;
}

// Emblema "Rei da Arena" (Data/Interface/eminence_reidaarena.ozt). Sem o arquivo, fica o texto.
bool EmblemaRei()
{
    static int estado = 0; // 0 = nao tentou, 1 = carregou, -1 = faltou
    if (estado == 0)
    {
        estado = LoadBitmap(L"Interface\\eminence_reidaarena.tga", kTexturaRei, GL_LINEAR, GL_CLAMP_TO_EDGE, false) ? 1 : -1;
    }
    return estado == 1;
}

bool EhRei(const std::wstring& titulo)
{
    std::wstring t = titulo;
    for (auto& ch : t)
    {
        ch = static_cast<wchar_t>(std::towlower(ch));
    }
    return t.find(L"rei da arena") != std::wstring::npos;
}
} // namespace

void Render()
{
    auto& lista = Lista();
    if (g_pRenderText == nullptr)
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
        const int tipo = TipoEmblema(c);
        if (it == lista.end() && tipo == 0)
        {
            continue;
        }

        vec3_t Position;
        Vector(o->Position[0], o->Position[1], o->Position[2] + o->BoundingBoxMax[2] + 125.f, Position);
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

        if (tipo != 0 && Emblema(tipo))
        {
            // emblema GM / Staff acima do nome, pulsando de leve
            const float tamanho = 44.f + 2.f * static_cast<float>(std::sin(WorldTime * 0.004));
            EnableAlphaTest();
            RenderBitmap(tipo == 2 ? kTexturaStaff : kTexturaGM, static_cast<float>(x) - tamanho / 2.f,
                         static_cast<float>(y) - tamanho + 10.f, tamanho, tamanho);
            y -= static_cast<int>(tamanho) - 4; // titulo (Rei da Arena) vai para cima do emblema
        }
        if (it == lista.end())
        {
            continue;
        }

        if (EhRei(it->second) && EmblemaRei())
        {
            // emblema dourado com a caveira coroada, centrado acima do nome
            constexpr float largura = 150.f;
            constexpr float altura = largura / 2.f; // imagem 512x256 (potencia de 2), emblema na parte de baixo
            EnableAlphaTest();
            RenderBitmap(kTexturaRei, static_cast<float>(x) - largura / 2.f, static_cast<float>(y) - altura + 6.f,
                         largura, altura);
            continue;
        }

        std::wstring texto = L"\u00AB " + it->second + L" \u00BB";
        for (auto& ch : texto)
        {
            ch = static_cast<wchar_t>(std::towupper(ch));
        }
        g_pRenderText->SetBgColor(70, 8, 4, 200);
        g_pRenderText->SetTextColor(255, 214, 90, 255);
        g_pRenderText->RenderText(x, y, texto.c_str(), 0, 0, RT3_WRITE_CENTER);
    }
}
} // namespace Eminence::Titulos
