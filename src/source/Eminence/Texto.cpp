#include "stdafx.h"
#include "Eminence/Texto.h"

#include "Data/Translation/MultiLanguage.h"

#include <cstring>

namespace Eminence::Texto
{
namespace
{
bool EhUtf8(const char* texto, std::size_t tamanho)
{
    for (std::size_t k = 0; k < tamanho;)
    {
        const auto c = static_cast<unsigned char>(texto[k]);
        const std::size_t extra = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 9;
        if (extra == 9 || k + extra >= tamanho)
        {
            return extra == 0 && k < tamanho;
        }
        for (std::size_t m = 1; m <= extra; ++m)
        {
            if ((static_cast<unsigned char>(texto[k + m]) & 0xC0) != 0x80)
            {
                return false;
            }
        }
        k += extra + 1;
    }
    return true;
}
} // namespace

void ConverterArquivo(wchar_t* destino, const char* origem, std::size_t tamanhoOrigem)
{
    // o destino tem o mesmo numero de letras que a origem: guarda uma para o fim do texto
    const std::size_t tamanho = strnlen(origem, tamanhoOrigem > 0 ? tamanhoOrigem - 1 : 0);
    if (EhUtf8(origem, tamanho))
    {
        CMultiLanguage::ConvertFromUtf8(destino, origem, static_cast<int>(tamanhoOrigem));
        return;
    }
    for (std::size_t k = 0; k < tamanho; ++k)
    {
        destino[k] = static_cast<wchar_t>(static_cast<unsigned char>(origem[k]));
    }
    destino[tamanho] = L'\0';
}
} // namespace Eminence::Texto
