#pragma once

#include <functional>

// Saida com contagem: "Sair do jogo", "Trocar servidor" e "Trocar personagem" esperam 5 segundos
// antes de sair. Andar ou apertar ESC cancela.
namespace Eminence::Saida
{
void Agendar(const wchar_t* oQue, std::function<void()> acao);
void Atualizar(); // chamado a cada quadro na cena do jogo
} // namespace Eminence::Saida
