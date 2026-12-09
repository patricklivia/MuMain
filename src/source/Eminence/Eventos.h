#pragma once

// Eminence: painel "Invasoes & Eventos" (tecla N).
// A agenda oficial fica aqui (um lugar so); o estado ao vivo vem do servidor pelo comando
// "/eventos", que responde com a linha escondida
//   #EMEV|agoraUnix|id,estado,inicioUnix,fimUnix,proximaUnix,mapa;...
// (estado 1 = acontecendo, 0 = parado, x = desligado no servidor). O relogio do PC nunca e a
// autoridade: as contagens usam a hora do servidor (agora + tempo passado desde a resposta).

#include <string>
#include <vector>

namespace Eminence::Eventos
{
enum class Categoria
{
    Invasao,
    Boss,
    Evento,
};

// Uma linha do painel, ja pronta para mostrar.
struct Linha
{
    std::wstring Id;
    std::wstring Nome;
    Categoria Tipo = Categoria::Evento;
    bool Ativo = false;          // acontecendo agora (servidor)
    bool Sincronizado = false;   // ja chegou estado do servidor para este evento
    bool Desligado = false;      // o servidor diz que o evento esta desligado
    bool ForaDaTemporada = false;
    long long Segundos = -1;     // ativo: quanto falta para terminar; parado: quanto falta para comecar; -1 = sem contagem
    std::wstring Horarios;       // agenda em horario de Brasilia
    std::wstring Local;          // mapa / comando
    std::wstring Premio;         // resumo de recompensa e regras
};

// Pede o estado ao servidor sem aparecer no chat (ao abrir o painel e a cada 30 s com ele aberto).
void PedirEstado();

// Le a linha do servidor; true se era do painel (e entao nao vai para o chat).
bool TryHandleServerMessage(const wchar_t* text);

// Ja chegou alguma resposta? Ha quanto tempo (segundos)?
bool TemEstado();
long long SegundosDesdeEstado();

// Linhas do painel na ordem de exibicao: acontecendo primeiro, depois a mais proxima.
std::vector<Linha> MontarLinhas();

// "HH:MM:SS" (ou "Xd HH:MM:SS").
std::wstring FormatarContagem(long long segundos);
} // namespace Eminence::Eventos
