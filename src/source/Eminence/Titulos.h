#pragma once

// Eminence: titulos em cima do nome (ex.: "Rei da Arena").
// O servidor (plugin EminenceTitulos) manda uma linha escondida "#EMTT|Nome:Titulo;Nome:Titulo;"
// com todos os titulos ativos; o Main desenha o titulo dourado em cima da cabeca do personagem.

namespace Eminence::Titulos
{
// Le a mensagem do servidor; true se era dos titulos (e entao nao vai para o chat).
bool TryHandleServerMessage(const wchar_t* text);

// Desenha os titulos em cima dos personagens visiveis (camada dos nomes).
void Render();
} // namespace Eminence::Titulos
