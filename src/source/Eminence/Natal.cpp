#include "stdafx.h"
#include "Eminence/Natal.h"

#include <ctime>
#include <filesystem>

namespace Eminence::Natal
{
namespace
{
// slots sem modelo na Lorencia (o EncTerrain142.obj ja foi remapeado para eles)
constexpr int kSlots[] = {134, 135, 136, 137, 138, 139, 147, 148, 149, 112, 113, 114, 86, 87,
                          88, 89, 61, 62, 63, 64, 47, 48, 49, 53, 54, 79, 94, 104};
} // namespace

bool LorenciaAtiva()
{
    // Desligado (25/11/2026): a nossa Lorencia e personalizada (rio, muro, area do circulo) e o
    // servidor usa essas paredes; o mapa de Natal baixado e da Lorencia original e nao bate.
    return false;

    std::error_code erro;
    if (std::filesystem::exists("natal-teste.txt", erro))
    {
        return true;
    }

    const std::time_t agora = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &agora);
    const int mes = local.tm_mon + 1;
    const int dia = local.tm_mday;
    return mes == 12 || (mes == 1 && dia <= 6);
}

const int* SlotsExtras(int& quantidade)
{
    quantidade = static_cast<int>(sizeof(kSlots) / sizeof(kSlots[0]));
    return kSlots;
}
} // namespace Eminence::Natal
