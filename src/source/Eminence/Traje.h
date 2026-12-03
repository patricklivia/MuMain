#pragma once

// Eminence: inventario visual (traje).
// O servidor (plugin EminenceTraje) guarda 8 espacos de traje (arma 1, arma 2, elmo, armadura,
// calca, luvas, botas, asa) e responde "/traje dados" com uma linha escondida
// "#EMTJ|g/n/l,...(8 espacos, - vazio)|espaco:g/n/l,...(itens de traje da bolsa)".
// Os outros jogadores recebem a aparencia do traje direto do servidor; o proprio personagem
// e trocado aqui (o Main desenha o heroi a partir do equipamento).

class CHARACTER;

namespace Eminence::Traje
{
// Le a mensagem do servidor; true se era do traje (e entao nao vai para o chat).
bool TryHandleServerMessage(const wchar_t* text);

// Botao "Traje" do inventario: pede os dados e abre o menu do traje.
void AbrirMenu();

// Fim de SetCharacterClass(Hero): coloca o traje por cima do equipamento.
void AplicarNoHeroi(CHARACTER* c);

// Modo traje do inventario (V): os espacos de equipamento mostram o traje (segundo inventario).
bool ModoTraje();
void AlternarModo();
void SairModo();

// Peca do traje no espaco (0..7, igual ao EQUIPMENT_*); false se vazio.
bool PecaNoEspaco(int espaco, int& type, int& level);

// Pedidos ao servidor: vestir o item de traje do espaco da bolsa (slot do servidor) / tirar do traje.
void Vestir(int slotDaBolsa, int espaco);
void Tirar(int espaco);
} // namespace Eminence::Traje
