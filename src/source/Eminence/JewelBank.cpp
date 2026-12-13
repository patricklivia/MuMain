#include "stdafx.h"
#include "Eminence/JewelBank.h"

#include "Audio/DSPlaySound.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Network/Server/WSclient.h"
#include "UI/Core/WindowSystem.h"
#include "UI/Dialogs/GenericConfirmDialog.h"

#include <algorithm>
#include <cwchar>

namespace Eminence::JewelBank
{
namespace
{
std::vector<Entry>& MutableEntries()
{
    static std::vector<Entry> entries{
        {ITEM_POTION + 13, L"bless", L"Jewel of Bless"},
        {ITEM_POTION + 14, L"soul", L"Jewel of Soul"},
        {ITEM_POTION + 16, L"life", L"Jewel of Life"},
        {ITEM_WING + 15, L"chaos", L"Jewel of Chaos"},
        {ITEM_POTION + 22, L"creation", L"Jewel of Creation"},
        {ITEM_POTION + 31, L"guardian", L"Jewel of Guardian"},
        {ITEM_POTION + 41, L"gemstone", L"Gemstone"},
        {ITEM_POTION + 42, L"harmony", L"Jewel of Harmony"},
        {ITEM_POTION + 200, L"level", L"Jewel of Level"},
        {ITEM_POTION + 201, L"adicional", L"Jewel of Adicional"},
        {ITEM_POTION + 202, L"excelente", L"Jewel of Excellent"},
        {ITEM_POTION + 203, L"skill", L"Jewel of Skill"},
        {ITEM_POTION + 204, L"full", L"Jewel of Full"},
        {ITEM_POTION + 205, L"visual", L"Jewel of Visual"},
    };
    return entries;
}

bool g_hasData = false;

void SendSilently(const std::wstring& command)
{
    if (SocketClient == nullptr || Hero == nullptr)
    {
        return;
    }

    SocketClient->ToGameServer()->SendPublicChatMessage(MU_C16(Hero->ID), MU_C16(command.c_str()));
}
} // namespace

const std::vector<Entry>& Entries()
{
    return MutableEntries();
}

bool HasData()
{
    return g_hasData;
}

void RequestData()
{
    SendSilently(L"/banco dados");
}

bool TryHandleServerMessage(const wchar_t* text)
{
    static constexpr wchar_t Prefix[] = L"#EMJB|";
    if (text == nullptr || std::wcsncmp(text, Prefix, 6) != 0)
    {
        return false;
    }

    auto& entries = MutableEntries();
    for (auto& entry : entries)
    {
        entry.Count = 0;
    }

    // grupo/numero=qtd;grupo/numero=qtd;...
    const wchar_t* p = text + 6;
    while (*p != L'\0')
    {
        int group = 0, number = 0;
        long long count = 0;
        if (std::swscanf(p, L"%d/%d=%lld", &group, &number, &count) == 3)
        {
            const int type = group * MAX_ITEM_INDEX + number;
            for (auto& entry : entries)
            {
                if (entry.Type == type)
                {
                    entry.Count = count;
                }
            }
        }

        const wchar_t* next = std::wcschr(p, L';');
        if (next == nullptr)
        {
            break;
        }
        p = next + 1;
    }

    g_hasData = true;
    return true;
}

const Entry* FindByItemType(int itemType)
{
    for (const auto& entry : Entries())
    {
        if (entry.Type == itemType)
        {
            return &entry;
        }
    }

    return nullptr;
}

void Deposit(const Entry& entry)
{
    SendSilently(std::wstring(L"/depositar ") + entry.Alias);
    RequestData();
    PlayBuffer(SOUND_GET_ITEM01);
}

void AskWithdraw(const Entry& entry)
{
    if (entry.Count <= 0)
    {
        return;
    }

    const std::wstring alias = entry.Alias;
    const long long available = entry.Count;

    mu::ui::window::GenericDialogConfig cfg;
    cfg.title = entry.Name;
    cfg.primaryLabel = L"Sacar";
    cfg.showCancel = true;
    cfg.cancelLabel = L"Fechar";
    cfg.lines.push_back({L"No banco: " + std::to_wstring(available), true});
    cfg.lines.push_back({L"Quantas quer tirar para a bolsa?"});
    mu::ui::window::GenericDialogConfig::InputField input;
    input.mode = mu::ui::window::GenericDialogConfig::InputField::Mode::Text;
    input.numericOnly = true;
    input.maxLength = 9;
    input.initialText = L"1";
    input.maxValue = [available] { return static_cast<std::uint64_t>(std::min<long long>(available, 999999999)); };
    cfg.input = std::move(input);
    cfg.onPrimary = [alias]
    {
        const std::wstring typed = mu::ui::window::g_pGenericConfirmDialog->GetInputText();
        const long long amount = typed.empty() ? 0 : std::wcstoll(typed.c_str(), nullptr, 10);
        if (amount <= 0)
        {
            return;
        }

        SendSilently(L"/sacar " + alias + L" " + std::to_wstring(amount));
        RequestData();
    };
    mu::ui::window::g_pGenericConfirmDialog->Show(std::move(cfg));
}

bool IsSpecialJewelType(int itemType)
{
    return itemType >= ITEM_POTION + 200 && itemType <= ITEM_POTION + 208; // 206 = R. Visual, 207/208 = Jewel of Ancient 1/2
}
} // namespace Eminence::JewelBank

namespace Eminence::JewelBank
{
namespace
{
bool g_windowShowsBank = true;
}

void SetWindowShowsBank(bool showsBank)
{
    g_windowShowsBank = showsBank;
    if (showsBank)
    {
        g_hasData = false;
    }
}

bool WindowShowsBank()
{
    return g_windowShowsBank;
}
} // namespace Eminence::JewelBank
