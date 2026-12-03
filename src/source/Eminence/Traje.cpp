#include "stdafx.h"
#include "Eminence/Traje.h"

#include "Data/GameData/ItemData/ItemAttributeConversion.h"
#include "Data/GameData/ItemData/ItemModelSlots.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInfomation.h"
#include "Network/Server/WSclient.h"
#include "Scenes/SceneCore.h"
#include "UI/Dialogs/GenericMenuDialog.h"

#include <array>
#include <cwchar>
#include <string>
#include <vector>

namespace Eminence::Traje
{
namespace
{
constexpr int Espacos = 8;

struct Peca
{
    int Type = -1; // tipo do item no cliente (grupo * MAX_ITEM_INDEX + numero), -1 = vazio
    int Level = 0;
};

struct NaBolsa
{
    int Slot = 0; // espaco da bolsa no servidor
    Peca Item;
};

std::array<Peca, Espacos> g_traje{};
std::vector<NaBolsa> g_bolsa;
bool g_temDados = false;
DWORD g_abrirMenuAte = 0;  // abre o menu quando os dados chegarem (ate esse tempo)
std::wstring g_pedidoPara; // personagem para quem ja pedimos os dados ao entrar
bool g_modo = false;       // inventario mostrando o traje

const wchar_t* const Nomes[Espacos] = {L"Arma (mao 1)", L"Arma (mao 2)", L"Elmo", L"Armadura", L"Calca", L"Luvas", L"Botas", L"Asa"};

void EnviarEscondido(const std::wstring& comando)
{
    if (SocketClient == nullptr || Hero == nullptr)
    {
        return;
    }

    SocketClient->ToGameServer()->SendPublicChatMessage(MU_C16(Hero->ID), MU_C16(comando.c_str()));
}

bool LerPeca(const wchar_t* p, Peca& peca)
{
    int grupo = 0, numero = 0, level = 0;
    if (p == nullptr || std::swscanf(p, L"%d/%d/%d", &grupo, &numero, &level) != 3 || grupo < 0 || grupo >= MAX_ITEM_TYPE || numero < 0 || numero >= MAX_ITEM_INDEX)
    {
        peca = {};
        return false;
    }

    peca.Type = grupo * MAX_ITEM_INDEX + numero;
    peca.Level = level;
    return true;
}

std::wstring NomeDe(const Peca& peca)
{
    if (peca.Type < 0 || peca.Type >= MAX_ITEM || ItemAttribute == nullptr)
    {
        return L"?";
    }

    std::wstring nome = Data::Items::ReadItemAttributeName(ItemAttribute[peca.Type]);
    if (nome.empty())
    {
        nome = L"Item " + std::to_wstring(peca.Type / MAX_ITEM_INDEX) + L"/" + std::to_wstring(peca.Type % MAX_ITEM_INDEX);
    }

    if (peca.Level > 0)
    {
        nome += L" +" + std::to_wstring(peca.Level);
    }

    return nome;
}

void MostrarMenu()
{
    using namespace mu::ui::window;
    if (g_pGenericMenuDialog == nullptr)
    {
        return;
    }

    GenericMenuConfig cfg;
    cfg.title = L"Traje (inventario visual)";
    cfg.highlightTitle = true;
    cfg.lines.push_back({L"O traje so muda a aparencia: os status continuam do item equipado."});
    cfg.lines.push_back({L"Jewel of Visual no item = vira traje. Arraste o traje no equipamento para vestir."});

    bool vazio = true;
    for (int i = 0; i < Espacos; ++i)
    {
        if (g_traje[i].Type < 0)
        {
            continue;
        }

        vazio = false;
        GenericMenuConfig::MenuButton botao;
        botao.label = std::wstring(L"Tirar ") + Nomes[i] + L": " + NomeDe(g_traje[i]);
        const int espaco = i;
        botao.onClick = [espaco]
        {
            g_abrirMenuAte = GetTickCount() + 5000;
            EnviarEscondido(L"/traje tirar " + std::to_wstring(espaco));
        };
        cfg.buttons.push_back(std::move(botao));
    }

    for (const auto& item : g_bolsa)
    {
        GenericMenuConfig::MenuButton botao;
        botao.label = L"Vestir: " + NomeDe(item.Item);
        const int slot = item.Slot;
        botao.onClick = [slot]
        {
            g_abrirMenuAte = GetTickCount() + 5000;
            EnviarEscondido(L"/traje por " + std::to_wstring(slot));
        };
        cfg.buttons.push_back(std::move(botao));
    }

    if (vazio && g_bolsa.empty())
    {
        cfg.lines.push_back({L"Seu traje esta vazio e voce nao tem itens de traje na bolsa.", true});
    }

    GenericMenuConfig::MenuButton fechar;
    fechar.label = L"Fechar";
    fechar.dismiss = true;
    fechar.compact = true;
    cfg.buttons.push_back(std::move(fechar));
    g_pGenericMenuDialog->Show(std::move(cfg));
}
} // namespace

bool TryHandleServerMessage(const wchar_t* text)
{
    static constexpr wchar_t Prefixo[] = L"#EMTJ|";
    if (text == nullptr || std::wcsncmp(text, Prefixo, 6) != 0)
    {
        return false;
    }

    g_traje = {};
    g_bolsa.clear();

    // 1a parte: os 8 espacos do traje, separados por ','
    const wchar_t* p = text + 6;
    for (int i = 0; i < Espacos && p != nullptr && *p != L'\0' && *p != L'|'; ++i)
    {
        LerPeca(p, g_traje[i]);
        const wchar_t* sep = std::wcspbrk(p, L",|");
        if (sep == nullptr || *sep == L'|')
        {
            p = sep;
            break;
        }
        p = sep + 1;
    }

    // 2a parte: itens de traje da bolsa, espaco:g/n/l separados por ','
    if (p != nullptr && *p != L'|')
    {
        p = std::wcschr(p, L'|');
    }
    while (p != nullptr && *p != L'\0')
    {
        ++p; // pula '|' ou ','
        int slot = 0;
        NaBolsa item;
        if (std::swscanf(p, L"%d:", &slot) == 1)
        {
            const wchar_t* doisPontos = std::wcschr(p, L':');
            if (doisPontos != nullptr && LerPeca(doisPontos + 1, item.Item))
            {
                item.Slot = slot;
                g_bolsa.push_back(item);
            }
        }
        p = std::wcschr(p, L',');
    }

    g_temDados = true;
    if (Hero != nullptr && CharacterMachine != nullptr)
    {
        g_pedidoPara = Hero->ID;
        SetCharacterClass(Hero);
    }

    if (g_abrirMenuAte != 0 && GetTickCount() <= g_abrirMenuAte)
    {
        g_abrirMenuAte = 0;
        MostrarMenu();
    }

    return true;
}

bool ModoTraje()
{
    return g_modo;
}

void AlternarModo()
{
    g_modo = !g_modo;
    if (g_modo)
    {
        EnviarEscondido(L"/traje dados");
    }
}

void SairModo()
{
    g_modo = false;
}

bool PecaNoEspaco(int espaco, int& type, int& level)
{
    if (espaco < 0 || espaco >= Espacos || g_traje[espaco].Type < 0)
    {
        return false;
    }

    type = g_traje[espaco].Type;
    level = g_traje[espaco].Level;
    return true;
}

void Vestir(int slotDaBolsa, int espaco)
{
    EnviarEscondido(L"/traje por " + std::to_wstring(slotDaBolsa) + L" " + std::to_wstring(espaco));
}

void Tirar(int espaco)
{
    EnviarEscondido(L"/traje tirar " + std::to_wstring(espaco));
}

void AbrirMenu()
{
    g_abrirMenuAte = GetTickCount() + 5000;
    EnviarEscondido(L"/traje dados");
}

void AplicarNoHeroi(CHARACTER* c)
{
    if (c == nullptr || c != Hero || CharacterMachine == nullptr)
    {
        return;
    }

    // ao entrar no jogo com um personagem, pede o traje dele uma vez
    if (g_pedidoPara != Hero->ID)
    {
        g_traje = {};
        g_bolsa.clear();
        g_temDados = false;
        if (SceneFlag == MAIN_SCENE)
        {
            g_pedidoPara = Hero->ID;
            EnviarEscondido(L"/traje dados");
        }
        return;
    }

    if (!g_temDados)
    {
        return;
    }

    ITEM* equipamento = CharacterMachine->Equipment;

    // armas: so com uma arma do mesmo tipo equipada (igual ao servidor, para nao trocar as animacoes)
    for (int i = 0; i < 2; ++i)
    {
        const Peca& peca = g_traje[i];
        if (peca.Type < 0 || equipamento[i].Type == -1 || equipamento[i].Type / MAX_ITEM_INDEX != peca.Type / MAX_ITEM_INDEX)
        {
            continue;
        }

        c->Weapon[i].Type = Data::Items::ToModelSlot(peca.Type);
        c->Weapon[i].Level = peca.Level;
        c->Weapon[i].ExcellentFlags = 0;
        c->Weapon[i].AncientDiscriminator = 0;
    }

    // set: elmo, armadura, calca, luvas, botas
    static constexpr int Partes[5] = {BODYPART_HELM, BODYPART_ARMOR, BODYPART_PANTS, BODYPART_GLOVES, BODYPART_BOOTS};
    for (int i = 0; i < 5; ++i)
    {
        const Peca& peca = g_traje[EQUIPMENT_HELM + i];
        if (peca.Type < 0)
        {
            continue;
        }

        auto& parte = c->BodyPart[Partes[i]];
        parte.Type = Data::Items::ToModelSlot(peca.Type);
        parte.Level = peca.Level;
        parte.ExcellentFlags = 0;
        parte.AncientDiscriminator = 0;
    }

    // asa
    if (g_traje[EQUIPMENT_WING].Type >= 0)
    {
        c->Wing.Type = Data::Items::ToModelSlot(g_traje[EQUIPMENT_WING].Type);
        c->Wing.Level = g_traje[EQUIPMENT_WING].Level;
    }
}
} // namespace Eminence::Traje
