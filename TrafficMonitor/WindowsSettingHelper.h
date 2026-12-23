#pragma once
class CWindowsSettingHelper
{
public:
    static bool IsWindows10LightTheme();
    static void CheckWindows10LightTheme();
    static bool IsDotNetFramework4Point5Installed();
    static bool IsTaskbarShowingInAllDisplays();

    static bool IsTaskbarWidgetsBtnShown();
    static bool IsTaskbarCenterAlign();

private:
    static LONG GetDWORDRegKeyData(HKEY hKey, const wstring& strValueName, DWORD& dwValueData);
    static bool GetDWORDRegKeyData(HKEY keyParent, const wstring& strKeyName, const wstring& strValueName, DWORD& dwValueData);

private:
    static 	bool m_light_theme;
};

