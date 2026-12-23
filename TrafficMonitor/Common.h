#pragma once
#include "CommonData.h"
#include "CVariant.h"
#include <set>
#include <functional>

class CCommon
{
public:
    CCommon();
    ~CCommon();
    static wstring StrToUnicode(const char* str, bool utf8 = false);

    static string UnicodeToStr(const wchar_t* wstr, bool utf8 = false);

    static wstring AsciiToUnicode(const string& str);
    static string AsciiToStr(const std::wstring& wstr);

    static void StringNormalize(std::string& str);
    static void StringNormalize(std::wstring& str);

    static void StringSplit(const std::string& str, char div_ch, vector<std::string>& results, bool skip_empty = true, bool trim = true);
    static void StringSplit(const std::wstring& str, wchar_t div_ch, vector<std::wstring>& results, bool skip_empty = true, bool trim = true);

    static void StringSplit(const std::string& str, const std::string& div_str, vector<std::string>& results, bool skip_empty = true, bool trim = true);
    static void StringSplit(const std::wstring& str, const std::wstring& div_str, vector<std::wstring>& results, bool skip_empty = true, bool trim = true);

    static bool StringTransform(std::string& str, bool upper);
    static bool StringTransform(std::wstring& str, bool upper);

    static bool GetFileContent(const wchar_t* file_path, string& contents_buff, bool binary = true);

    static const char* GetFileContent(const wchar_t* file_path, size_t& length, bool binary = true);

    static CString DataSizeToString(unsigned long long size, const PublicSettingData& cfg);

    static CString DataSizeToString(unsigned long long size, bool with_space = true);

    static CString TemperatureToString(float temperature, const PublicSettingData& cfg);

    static CString UsageToString(int usage, const PublicSettingData& cfg);
    static CString FreqToString(float usage, const PublicSettingData& cfg);
    //static CString KBytesToString(unsigned int kb_size);
    static CString KBytesToString(unsigned __int64 kb_size);

    static __int64 CompareFileTime2(FILETIME time1, FILETIME time2);

    static void WriteLog(const char* str_text, LPCTSTR file_path);
    static void WriteLog(const wchar_t* str_text, LPCTSTR file_path);

    static BOOL CreateFileShortcut(LPCTSTR lpszLnkFileDir, LPCTSTR lpszFileName = NULL, LPCTSTR lpszLnkFileName = NULL, LPCTSTR lpszWorkDir = NULL, WORD wHotkey = 0, LPCTSTR lpszDescription = NULL, int iShowCmd = SW_SHOWNORMAL);

    static wstring GetStartUpPath();

    static void GetFiles(const wchar_t* path, vector<wstring>& files);

    static void GetFiles(const wchar_t* path, std::function<void(const wstring&)> func);

    static bool FileExist(LPCTSTR file_name);

    static bool IsFolder(const wstring& path);

    static bool MoveAFile(LPCTSTR exist_file, LPCTSTR new_file);

    static SYSTEMTIME CompareSystemTime(SYSTEMTIME a, SYSTEMTIME b);

    static ULONGLONG GetCurrentTimeSinceEpochMilliseconds();

    static wstring GetModuleDir();

    static wstring GetSystemDir();

    static wstring GetTemplateDir();

    static wstring GetAppDataConfigDir();

    static void DrawWindowText(CDC* pDC, CRect rect, LPCTSTR lpszString, COLORREF color, COLORREF back_color);

    //static void SetDrawArea(CDC* pDC, CRect rect);

    static bool IsForegroundFullscreen(HMONITOR hMonitor = NULL);

    static bool CopyStringToClipboard(const wstring& str);

    static wstring GetJsonValueSimple(const wstring& json_str, const wstring& name);

    static bool GetURL(const wstring& url, std::string& result, const wstring& user_agent = wstring());
    static bool GetURL(const wstring& url, wstring& result, bool utf8 = false, const wstring& user_agent = wstring());

    static void GetInternetIp(wstring& ip_address, wstring& ip_location, bool global);

    static void GetInternetIp2(wstring& ip_address, wstring& ip_location, bool ipv6);

    static void SetRect(CRect& rect, int x, int y, int width, int height);

    static CString LoadText(const wchar_t* id, LPCTSTR back_str = nullptr);
    static CString LoadText(LPCTSTR front_str, const wchar_t* id, LPCTSTR back_str);

    static CString StringFormat(LPCTSTR format_str, const std::initializer_list<CVariant>& paras);

    static CString LoadTextFormat(const wchar_t* id, const std::initializer_list<CVariant>& paras);

    static CString IntToString(__int64 n, bool thousand_separation = false, bool is_unsigned = false);

    static void NormalizeFont(LOGFONT& font);

    static void WStringCopy(wchar_t* str_dest, int dest_size, const wchar_t* str_source, int source_size = INT_MAX);

    static bool StringReplace(wstring& str, const wstring& str_old, const wstring& str_new);

    /// <summary>
    /// </summary>
    static double StringSimilarDegree_LD(const std::string& srcString, const std::string& matchString);
    static double StringSimilarDegree_LD(const std::wstring& srcString, const std::wstring& matchString);
    
    static void SetThreadLanguage(WORD language);

    static void SetColorMode(ColorMode mode);

    static void TransparentColorConvert(COLORREF& transparent_color);

    static void SetDialogFont(CWnd* pDlg, CFont* pFont);

    static CString GetTextResource(UINT id, int code_type);

    static CString GetLastCompileTime();

    static HICON LoadIconResource(UINT id, int size);

    static int GetMenuItemPosition(CMenu* pMenu, UINT id);

    static void LoadMenuResource(CMenu& menu, UINT res_id);

    static bool IsColorSimilar(COLORREF color1, COLORREF color2);

    static int CountOneBits(unsigned int value);

    static void SetNumberBit(unsigned int& num, int bit, bool value);

    static bool GetNumberBit(unsigned int num, int bit);

    template<class T>
    static void RemoveVectorDuplicateItem(vector<T>& vec)
    {
        std::set<T> si;
        for (auto it = vec.begin(); it != vec.end();)
        {
            if (si.count(*it) == 0)
            {
                si.insert(*it);
                ++it;
            }
            else
            {
                it = vec.erase(it);
            }
        }
    }

    template<class T>
    static void ValidatValue(T& value, const T& min_value, const T& max_value)
    {
        if (value < min_value)
            value = min_value;
        if (value > max_value)
            value = max_value;
    }

    static COLORREF GetWindowsThemeColor();

    static CString GetErrorMessage(DWORD error_code);
};

template <typename T, std::size_t N>
constexpr std::size_t GetArrayLength(const T (&)[N]) noexcept
{
    return N;
}

template <class T>
class CDefaultStaticVariableWrapperDtor
{
public:
    void operator()(T*){};
};
template <class T, class DTOR = CDefaultStaticVariableWrapperDtor<T>>
class CStaticVariableWrapper : private DTOR
{
private:
    T m_content;

public:
    template <class CTOR>
    CStaticVariableWrapper(CTOR ctor, DTOR dtor = {})
        : DTOR{dtor}
    {
        ctor(std::addressof(m_content));
    }
    ~CStaticVariableWrapper()
    {
        (*static_cast<DTOR*>(this))(std::addressof(m_content));
    }
    T& Get() noexcept
    {
        return m_content;
    }
    const T& Get() const noexcept
    {
        return m_content;
    }
};
template <class T, class CTOR, class DTOR = CDefaultStaticVariableWrapperDtor<T>>
auto MakeStaticVariableWrapper(CTOR ctor, DTOR dtor = {})
    -> CStaticVariableWrapper<T, DTOR>
{
    return {ctor, dtor};
}

template <class T>
void Destroy(T* p_memory)
{
    p_memory->~T();
}

template <class T, class... Args>
void EmplaceAt(T* p_memory, Args&&... args)
{
    ::new (p_memory) T(std::forward<Args>(args)...);
}
