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
};
} // namespace

CHARACTER* Criar(int tipo, int x, int y, int key)
{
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
