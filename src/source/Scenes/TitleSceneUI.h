//*****************************************************************************
// File: TitleSceneUI.h
//*****************************************************************************
#pragma once

// The title screen's loading-bar sprites -- extracted out of CUIMng since this has nothing to do
// with the CWin/CObject window-system
// merger that class otherwise exists for; it just happened to live there historically. Used only
// from WebzenScene.cpp (the title scene itself) and ZzzOpenData.cpp's OpenBasicData() (the
// asset-loading progress callbacks the title scene drives), so plain free functions rather than a
// singleton class -- there's no shared state anyone outside this pair needs to reach.
namespace TitleSceneUI
{
    void CreateSceneUI();
    void ReleaseSceneUI();
    void RenderSceneUI(HDC hDC, DWORD dwNow, DWORD dwTotal);
    // Eminence: enquanto a tela de carregamento esta aberta, desenha um quadro novo a cada ~33 ms
    // (chamado de dentro do carregamento de texturas e modelos), para as brasas e a luz se mexerem
    // em vez de a tela ficar parada entre um passo da barra e o outro.
    void Pulse();
}
