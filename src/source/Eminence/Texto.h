#pragma once

#include <cstddef>

namespace Eminence::Texto
{
// Os arquivos em portugues (movereq, harmony...) vieram em Latin-1, nao UTF-8: "Ruinas" virava
// "Ru?nas". Converte como UTF-8 quando o texto e UTF-8 valido; senao, byte a byte (Latin-1).
void ConverterArquivo(wchar_t* destino, const char* origem, std::size_t tamanhoOrigem);
} // namespace Eminence::Texto
