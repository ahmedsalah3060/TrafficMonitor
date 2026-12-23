#pragma once
#include "PluginInterface.h"
#include <map>
#include "TaskbarItemOrderHelper.h"
#include <functional>

typedef ITMPlugin* (*pfTMPluginGetInstance)();

class CPluginManager
{
public:
    enum class PluginState
    {
        PS_SUCCEED,
        PS_MUDULE_LOAD_FAILED,
        PS_FUNCTION_GET_FAILED,
        PS_VERSION_NOT_SUPPORT,
        PS_DISABLE
    };

    struct PluginInfo
    {
        wstring file_path;
        HMODULE plugin_module{};  //dll module
        ITMPlugin* plugin{};
        std::vector<IPluginItem*> plugin_items;
        PluginState state{};
        DWORD error_code{};
        std::map<ITMPlugin::PluginInfoIndex, std::wstring> properties;
        std::wstring Property(ITMPlugin::PluginInfoIndex) const;
    };

    CPluginManager();
    ~CPluginManager();
    void LoadPlugins();

    const std::vector<IPluginItem*>& GetPluginItems() const;
    const std::vector<PluginInfo>& GetPlugins() const;
    IPluginItem* GetItemById(const std::wstring& item_id);
    IPluginItem* GetItemByIndex(int index);
    int GetItemIndex(IPluginItem* item) const;
    ITMPlugin* GetPluginByItem(IPluginItem* pItem);
    int GetPluginIndex(ITMPlugin* plugin) const;

    void EnumPlugin(std::function<void(ITMPlugin*)> func) const;

    void EnumPluginItem(std::function<void(IPluginItem*)> func) const;

    const std::set<CommonDisplayItem>& AllDisplayItemsWithPlugins();

    int GetItemWidth(IPluginItem* pItem, CDC* pDC);

private:
    static void ReplacePluginDrawTextFunction(HMODULE plgin_dll_module) noexcept;
    static void ReplaceMfcDrawTextFunction() noexcept;

private:
    std::vector<IPluginItem*> m_plugins;
    std::vector<PluginInfo> m_modules;
    std::set<CommonDisplayItem> m_all_display_items_with_plugins;
    std::map<IPluginItem*, ITMPlugin*> m_plguin_item_map;
};
