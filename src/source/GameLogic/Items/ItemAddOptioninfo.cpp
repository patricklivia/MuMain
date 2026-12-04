
#include "stdafx.h"
#include "Data/DataHandler/DataFileIO.h"
#include "Render/Textures/ZzzOpenglUtil.h"
#include "Render/Textures/ZzzTexture.h"
#include "UI/Core/UIManager.h"
#include "I18N/All.h"

#include "GameLogic/Items/ItemAddOptioninfo.h"

#include <cstdio>


#define ITEMADDOPTION_DATA_FILE L"Data\\Local\\ItemAddOption.bmd"

ItemAddOptioninfo* ItemAddOptioninfo::MakeInfo()
{
    auto* option = new ItemAddOptioninfo();
    return option;
}

ItemAddOptioninfo::ItemAddOptioninfo()
{
    if (const wchar_t* problem = OpenItemAddOptionInfoFile(ITEMADDOPTION_DATA_FILE))
    {
        wchar_t szMessage[256];
        ::mu_swprintf(szMessage, L"%ls %ls\r\n", ITEMADDOPTION_DATA_FILE, problem);
        g_ErrorReport.Write(szMessage);
        ::MessageBox(g_hWnd, szMessage, NULL, MB_OK);
        ::PostMessage(g_hWnd, WM_DESTROY, 0, 0);
    }

    // Eminence: "add roxo" (opcao 380 turbinada) dos itens novos, por cima da tabela original.
    // Cada linha: grupo numero tipo1 valor1 tipo2 valor2 (tipos iguais aos da tabela: 1 taxa de ataque,
    // 2 dano adicional, 3 taxa de defesa, 4 defesa, 5 HP maximo, 6 SD maximo, 7 SD automatico, 8 recuperacao de SD).
#ifdef _WIN32
    FILE* f = ::_wfopen(L"Data\\Eminence\\add-roxo.txt", L"r");
#else
    FILE* f = std::fopen("Data/Eminence/add-roxo.txt", "r");
#endif
    if (f != nullptr)
    {
        char linha[128];
        while (std::fgets(linha, sizeof(linha), f) != nullptr)
        {
            int g = 0, n = 0, t1 = 0, v1 = 0, t2 = 0, v2 = 0;
            if (std::sscanf(linha, "%d %d %d %d %d %d", &g, &n, &t1, &v1, &t2, &v2) == 6 && g >= 0 && g < MAX_ITEM_TYPE && n >= 0
                && n < MAX_ITEM_INDEX)
            {
                ITEM_ADD_OPTION& o = m_ItemAddOption[ITEMINDEX(g, n)];
                o.m_byOption1 = static_cast<BYTE>(t1);
                o.m_byValue1 = static_cast<WORD>(v1);
                o.m_byOption2 = static_cast<BYTE>(t2);
                o.m_byValue2 = static_cast<WORD>(v2);
            }
        }
        std::fclose(f);
    }
}

ItemAddOptioninfo::~ItemAddOptioninfo()
{
}

const wchar_t* ItemAddOptioninfo::OpenItemAddOptionInfoFile(const std::wstring& filename)
{
    FILE* fp = ::_wfopen(filename.c_str(), L"rb");
    if (fp != NULL)
    {
        int nSize = sizeof(ITEM_ADD_OPTION) * MAX_ITEM;

        const bool complete = DataFileIO::ReadExact(fp, m_ItemAddOption, nSize);
        ::fclose(fp);
        if (!complete)
        {
            return L"file corrupted.";
        }
        ::BuxConvert(reinterpret_cast<BYTE*>(m_ItemAddOption), nSize);

        return nullptr;
    }
    return L"file not found.";
}

void ItemAddOptioninfo::GetItemAddOtioninfoText(std::vector<std::wstring>& outtextlist, int type)
{
    int optiontype = 0;
    int optionvalue = 0;

    for (int i = 0; i < 2; ++i)
    {
        std::wstring text;
        wchar_t TempText[100];

        if (i == 0)
        {
            optiontype = m_ItemAddOption[type].m_byOption1;
            optionvalue = m_ItemAddOption[type].m_byValue1;
        }
        else
        {
            optiontype = m_ItemAddOption[type].m_byOption2;
            optionvalue = m_ItemAddOption[type].m_byValue2;
        }

        switch (optiontype)
        {
        case 1: mu_swprintf(TempText, I18N::Game::AttackSucessRateIncreaseD, optionvalue);
            break;
        case 2: mu_swprintf(TempText, I18N::Game::AdditionalDamageD, optionvalue);
            break;
        case 3: mu_swprintf(TempText, I18N::Game::DefenseSuccessRateIncreaseD, optionvalue);
            break;
        case 4: mu_swprintf(TempText, I18N::Game::DefensiveSkillD, optionvalue);
            break;
        case 5: mu_swprintf(TempText, I18N::Game::MaxHPIncreaseD, optionvalue);
            break;
        case 6: mu_swprintf(TempText, I18N::Game::MaxSDIncreaseD, optionvalue);
            break;
        case 7: mu_swprintf(TempText, I18N::Game::SDAutoRecovery);
            break;
        case 8: mu_swprintf(TempText, I18N::Game::SDRecoveryRateIncreaseD, optionvalue);
            break;
        }

        text = TempText;
        outtextlist.push_back(text);
    }
}