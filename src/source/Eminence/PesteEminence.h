#pragma once

// Eminence: set Peste Eminence (7 a 11 / 116 e 117) fosco, sem as faiscas do +15,
// com fumaca negra saindo do corpo.

struct CHARACTER;
struct OBJECT;

namespace Eminence::Peste
{
// A peca (tipo de modelo de uma parte do corpo) e do set Peste Eminence?
bool IsPesteModel(int modelType);

// Item novo do Eminence (numero 100+ nos grupos 0-11, 200+ nos grupos 12-14): fica fosco.
bool IsCustomModel(int modelType);

// Quantas pecas do set o personagem esta usando (0 a 5).
int CountPieces(const CHARACTER* c);

// Solta a fumaca negra em volta do personagem (chamado a cada quadro).
void SpawnSmoke(const CHARACTER* c, const OBJECT* o);
} // namespace Eminence::Peste

// Eminence: ajustes que da para mudar sem recompilar o Main (Data\Eminence\eminence-ajustes.txt).
namespace Eminence::Ajustes
{
struct Montaria
{
    float frente = 0.f;   // anda o modelo para frente (+) ou para tras (-) em relacao ao personagem
    float altura = 0.f;   // sobe (+) ou desce (-) o modelo
    float escala = 0.9f;  // tamanho do modelo montado
    float icone = 0.0005f; // tamanho no inventario
};
struct Pet
{
    int parado = 0;          // acao do modelo parado
    int andando = 1;         // acao do modelo andando
    float animacao = 0.6f;   // velocidade da animacao andando (parado e a metade)
    float velocidade = 1.f;  // multiplica a velocidade de andar
};
const Montaria& GetMontaria(int numero); // 1 a 7
const Pet& GetPet(int numero);           // 200 a 230
} // namespace Eminence::Ajustes
