#include "stdafx.h"
#include "Eminence/Monstros.h"

#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzOpenData.h"

namespace Eminence::Monstros
{
namespace
{
struct Boss
{
    int numero;
    EMonsterModelType modelo;
    float escala;
};

const Boss kBosses[] = {
    {700, MONSTER_MODEL_EMINENCE_PAPAI_NOEL, 1.6f},
    {701, MONSTER_MODEL_EMINENCE_LILITH, 1.4f},
    {702, MONSTER_MODEL_EMINENCE_DRAGON_RED, 1.3f},
    {703, MONSTER_MODEL_EMINENCE_EVIL_KUNDUM, 1.3f},
    {704, MONSTER_MODEL_EMINENCE_DARKNESS, 1.4f},
    {705, MONSTER_MODEL_EMINENCE_ARCANE_GOLEM, 1.3f},
    {711, MONSTER_MODEL_EMINENCE_SHIFU, 1.0f}, // NPC Mestre Shifu (Vila Shinobi)
    {712, MONSTER_MODEL_EMINENCE_TIGR, 1.3f},
    {713, MONSTER_MODEL_EMINENCE_LOBISOMEM, 1.3f},
    {714, MONSTER_MODEL_EMINENCE_ANUBIS, 1.3f},
    {715, MONSTER_MODEL_EMINENCE_DIABOLIC, 1.3f},
    {716, MONSTER_MODEL_EMINENCE_CENTAURO, 1.3f},
    {717, MONSTER_MODEL_EMINENCE_ANJO_AZUL, 1.3f},
    {718, MONSTER_MODEL_EMINENCE_PRINCESA, 1.0f}, // NPC Princesa do Poder (Vila Shinobi)
};
// Invasao Naruto (706 a 710): ninjas exclusivos da Vila Shinobi (mapa 94), desenhados como
// personagens vestindo os sets ninja do Eminence (numero do set igual nos grupos 7 a 11).
struct Ninja
{
    int numero;
    int set;
    int arma;   // modelo da arma da mao direita (-1 = nenhuma)
    int arma2;  // mao esquerda
    int brilho; // nivel visual do set (+0 a +15)
    float escala;
};

const Ninja kNinjas[] = {
    {706, 122, MODEL_KRIS, MODEL_KRIS, 7, 1.0f},                    // Ninja da Nevoa (set Ninja)
    {707, 125, MODEL_BLADE, -1, 9, 1.05f},                         // Ninja do Som (set Shibai)
    {708, 112, MODEL_LIGHTING_SWORD, -1, 11, 1.1f},                // Renegado Uchiha (set Sasuke)
    {709, 111, MODEL_THUNDER_BLADE, -1, 13, 1.15f},                // Akatsuki Renegado (set Itachi)
    {710, 127, MODEL_DARK_BREAKER, MODEL_DARK_BREAKER, 15, 1.6f},  // Boss: Madara, o Espectro Uchiha
};

CHARACTER* CriarNinja(const Ninja& n, int x, int y, int key)
{
    CHARACTER* c = CreateCharacter(key, MODEL_PLAYER, static_cast<unsigned char>(x), static_cast<unsigned char>(y));
    if (c == nullptr)
    {
        return nullptr;
    }

    c->Object.Scale = n.escala;
    c->Class = CLASS_KNIGHT;
    const int partes[5][2] = {
        {BODYPART_HELM, MODEL_HELM}, {BODYPART_ARMOR, MODEL_ARMOR}, {BODYPART_PANTS, MODEL_PANTS},
        {BODYPART_GLOVES, MODEL_GLOVES}, {BODYPART_BOOTS, MODEL_BOOTS},
    };
    for (const auto& p : partes)
    {
        c->BodyPart[p[0]].Type = static_cast<short>(p[1] + n.set);
        c->BodyPart[p[0]].Level = static_cast<BYTE>(n.brilho);
        c->BodyPart[p[0]].ExcellentFlags = 0;
        c->BodyPart[p[0]].AncientDiscriminator = 0;
    }
    c->Weapon[0].Type = static_cast<short>(n.arma);
    c->Weapon[0].Level = static_cast<BYTE>(n.brilho);
    c->Weapon[1].Type = static_cast<short>(n.arma2);
    c->Weapon[1].Level = static_cast<BYTE>(n.brilho);
    c->Blood = true;
    return c;
}
} // namespace

CHARACTER* Criar(int tipo, int x, int y, int key)
{
    for (const Ninja& n : kNinjas)
    {
        if (n.numero == tipo)
        {
            return CriarNinja(n, x, y, key);
        }
    }

    for (const Boss& b : kBosses)
    {
        if (b.numero != tipo)
        {
            continue;
        }

        OpenMonsterModel(b.modelo);
        CHARACTER* c = CreateCharacter(key, MODEL_MONSTER01 + b.modelo, static_cast<unsigned char>(x), static_cast<unsigned char>(y));
        if (c != nullptr)
        {
            c->Object.Scale = b.escala;
            c->Weapon[0].Type = -1;
            c->Weapon[1].Type = -1;
            c->Blood = true;
        }
        return c;
    }

    return nullptr;
}
} // namespace Eminence::Monstros
