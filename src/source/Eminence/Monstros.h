#pragma once

class CHARACTER;

// Eminence: bosses novos (monstros 700 a 705) com modelos proprios (Data/Monsters/Models.json,
// slots MONSTER_MODEL_EMINENCE_*) e ninjas da Invasao Naruto (706 a 710, vestindo sets ninja).
// nullptr para outros numeros.
namespace Eminence::Monstros
{
CHARACTER* Criar(int tipo, int x, int y, int key);
}
