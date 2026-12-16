#include "stdafx.h"
#include "AppHistoryTrafficFile.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace
{

bool IsValidDate(int year, int month, int day)
{
    return year >= 1900 && year <= 3000 && month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

std::string EscapeJsonString(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s)
    {
        switch (c)
        {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20)
            {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                out += buf;
            }
            else
            {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    return out;
}

std::string EscapeCsvField(const std::string& field)
{
    if (field.find_first_of(",\"\n\r") == std::string::npos)
        return field;
    std::string out = "\"";
    for (char c : field)
    {
        if (c == '"')
            out += "\"\"";
        else
            out.push_back(c);
    }
    out.push_back('"');
    return out;
}

class JsonCursor
{
public:
    explicit JsonCursor(const std::string& src) : m_src(src) {}

    void SkipWs()
    {
        while (m_pos < m_src.size() &&
               std::isspace(static_cast<unsigned char>(m_src[m_pos])) != 0)
        {
            ++m_pos;
        }
    }

    bool Consume(char ch)
    {
        SkipWs();
        if (m_pos < m_src.size() && m_src[m_pos] == ch)
        {
            ++m_pos;
            return true;
        }
        return false;
    }

    bool ParseString(std::string& out)
    {
        SkipWs();
        if (m_pos >= m_src.size() || m_src[m_pos] != '"')
            return false;
        ++m_pos;
        out.clear();
        while (m_pos < m_src.size())
        {
            char c = m_src[m_pos++];
            if (c == '"')
                return true;
            if (c == '\\')
            {
                if (m_pos >= m_src.size())
                    return false;
                char esc = m_src[m_pos++];
                switch (esc)
                {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u':
                {
                    if (m_pos + 4 > m_src.size())
                        return false;
                    unsigned int code = 0;
                    for (int i = 0; i < 4; ++i)
                    {
                        char h = m_src[m_pos++];
                        code <<= 4;
                        if (h >= '0' && h <= '9')
                            code |= static_cast<unsigned int>(h - '0');
                        else if (h >= 'a' && h <= 'f')
                            code |= static_cast<unsigned int>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F')
                            code |= static_cast<unsigned int>(h - 'A' + 10);
                        else
                            return false;
                    }
                    if (code <= 0x7F)
                    {
                        out.push_back(static_cast<char>(code));
                    }
                    else if (code <= 0x7FF)
                    {
                        out.push_back(static_cast<char>(0xC0 | ((code >> 6) & 0x1F)));
                        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                    }
                    else
                    {
                        out.push_back(static_cast<char>(0xE0 | ((code >> 12) & 0x0F)));
                        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                    }
                    break;
                }
                default:
                    return false;
                }
            }
            else
            {
                out.push_back(c);
            }
        }
        return false;
    }

    bool ParseUint64(uint64_t& out)
    {
        SkipWs();
        if (m_pos >= m_src.size() || !std::isdigit(static_cast<unsigned char>(m_src[m_pos])))
            return false;
        uint64_t val = 0;
        while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos])))
        {
            const uint64_t digit = static_cast<uint64_t>(m_src[m_pos++] - '0');
            if (val > (UINT64_MAX - digit) / 10)
                return false;
            val = val * 10 + digit;
        }
        out = val;
        return true;
    }

    bool SkipValue()
    {
        SkipWs();
        if (m_pos >= m_src.size())
            return false;
        const char c = m_src[m_pos];
        if (c == '"')
        {
            std::string dummy;
            return ParseString(dummy);
        }
        if (c == '{')
        {
            ++m_pos;
            if (Consume('}'))
                return true;
            while (true)
            {
                std::string k;
                if (!ParseString(k) || !Consume(':') || !SkipValue())
                    return false;
                if (Consume(','))
                    continue;
                return Consume('}');
            }
        }
        if (c == '[')
        {
            ++m_pos;
            if (Consume(']'))
                return true;
            while (true)
            {
                if (!SkipValue())
                    return false;
                if (Consume(','))
                    continue;
                return Consume(']');
            }
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c)))
        {
            ++m_pos;
            while (m_pos < m_src.size() &&
                   (std::isdigit(static_cast<unsigned char>(m_src[m_pos])) || m_src[m_pos] == '.' ||
                    m_src[m_pos] == 'e' || m_src[m_pos] == 'E' || m_src[m_pos] == '+' ||
                    m_src[m_pos] == '-'))
            {
                ++m_pos;
            }
            return true;
        }
        if (m_src.compare(m_pos, 4, "true") == 0)
        {
            m_pos += 4;
            return true;
        }
        if (m_src.compare(m_pos, 5, "false") == 0)
        {
            m_pos += 5;
            return true;
        }
        if (m_src.compare(m_pos, 4, "null") == 0)
        {
            m_pos += 4;
            return true;
        }
        return false;
    }

private:
    const std::string& m_src;
    std::size_t m_pos = 0;
};

}  // namespace

CAppHistoryTrafficFile::CAppHistoryTrafficFile(const std::wstring& file_path)
    : m_file_path(file_path)
{
}

std::string CAppHistoryTrafficFile::FormatDateKey(int year, int month, int day)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
    return std::string(buf);
}

bool CAppHistoryTrafficFile::ParseDateKey(const std::string& key, int& year, int& month, int& day)
{
    if (key.size() != 10 || key[4] != '-' || key[7] != '-')
        return false;
    try
    {
        year = std::stoi(key.substr(0, 4));
        month = std::stoi(key.substr(5, 2));
        day = std::stoi(key.substr(8, 2));
    }
    catch (...)
    {
        return false;
    }
    return IsValidDate(year, month, day);
}

bool CAppHistoryTrafficFile::Load()
{
    if (m_file_path.empty())
        return false;
    std::ifstream ifs(m_file_path, std::ios::binary);
    if (!ifs.is_open())
        return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ParseJson(oss.str());
}

bool CAppHistoryTrafficFile::Save() const
{
    if (m_file_path.empty())
        return false;
    const std::wstring tmp_path = m_file_path + L".tmp";
    {
        std::ofstream ofs(tmp_path, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open())
            return false;
        const std::string data = SerializeJson();
        ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!ofs.good())
            return false;
    }
    return MoveFileExW(tmp_path.c_str(), m_file_path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

bool CAppHistoryTrafficFile::ParseJson(const std::string& content)
{
    std::map<std::string, std::map<std::string, AppCounters>> parsed;
    JsonCursor cur(content);
    if (!cur.Consume('{'))
        return false;
    if (!cur.Consume('}'))
    {
        while (true)
        {
            std::string root_key;
            if (!cur.ParseString(root_key) || !cur.Consume(':'))
                return false;
            if (root_key == "days")
            {
                if (!cur.Consume('{'))
                    return false;
                if (!cur.Consume('}'))
                {
                    while (true)
                    {
                        std::string date_key;
                        if (!cur.ParseString(date_key) || !cur.Consume(':'))
                            return false;
                        int y = 0, m = 0, d = 0;
                        const bool valid_date = ParseDateKey(date_key, y, m, d);
                        if (!cur.Consume('{'))
                            return false;
                        if (!cur.Consume('}'))
                        {
                            while (true)
                            {
                                std::string app_name;
                                if (!cur.ParseString(app_name) || !cur.Consume(':'))
                                    return false;
                                if (!cur.Consume('{'))
                                    return false;
                                uint64_t up_val = 0;
                                uint64_t down_val = 0;
                                if (!cur.Consume('}'))
                                {
                                    while (true)
                                    {
                                        std::string field;
                                        if (!cur.ParseString(field) || !cur.Consume(':'))
                                            return false;
                                        if (field == "up")
                                        {
                                            if (!cur.ParseUint64(up_val))
                                                return false;
                                        }
                                        else if (field == "down")
                                        {
                                            if (!cur.ParseUint64(down_val))
                                                return false;
                                        }
                                        else
                                        {
                                            if (!cur.SkipValue())
                                                return false;
                                        }
                                        if (cur.Consume(','))
                                            continue;
                                        if (!cur.Consume('}'))
                                            return false;
                                        break;
                                    }
                                }
                                if (valid_date && !app_name.empty() && (up_val > 0 || down_val > 0))
                                {
                                    auto& c = parsed[date_key][app_name];
                                    c.up_bytes += up_val;
                                    c.down_bytes += down_val;
                                }
                                if (cur.Consume(','))
                                    continue;
                                if (!cur.Consume('}'))
                                    return false;
                                break;
                            }
                        }
                        if (cur.Consume(','))
                            continue;
                        if (!cur.Consume('}'))
                            return false;
                        break;
                    }
                }
            }
            else
            {
                if (!cur.SkipValue())
                    return false;
            }
            if (cur.Consume(','))
                continue;
            if (!cur.Consume('}'))
                return false;
            break;
        }
    }
    m_days = std::move(parsed);
    return true;
}

std::string CAppHistoryTrafficFile::SerializeJson() const
{
    std::ostringstream oss;
    oss << "{\n  \"version\": 1,\n  \"days\": {";
    bool first_day = true;
    for (auto it = m_days.rbegin(); it != m_days.rend(); ++it)
    {
        if (it->second.empty())
            continue;
        if (!first_day)
            oss << ",";
        first_day = false;
        oss << "\n    \"" << EscapeJsonString(it->first) << "\": {";
        bool first_app = true;
        for (const auto& kv : it->second)
        {
            if (kv.second.up_bytes == 0 && kv.second.down_bytes == 0)
                continue;
            if (!first_app)
                oss << ",";
            first_app = false;
            oss << "\n      \"" << EscapeJsonString(kv.first) << "\": {\"up\": "
                << kv.second.up_bytes << ", \"down\": " << kv.second.down_bytes << "}";
        }
        oss << "\n    }";
    }
    if (!first_day)
        oss << "\n  ";
    oss << "}\n}\n";
    return oss.str();
}

void CAppHistoryTrafficFile::AddAppTraffic(int year, int month, int day,
                                           const std::string& app_name,
                                           uint64_t up_bytes, uint64_t down_bytes)
{
    if (!IsValidDate(year, month, day) || app_name.empty() || (up_bytes == 0 && down_bytes == 0))
        return;
    auto& c = m_days[FormatDateKey(year, month, day)][app_name];
    c.up_bytes += up_bytes;
    c.down_bytes += down_bytes;
}

std::vector<DailyAppTrafficEntry> CAppHistoryTrafficFile::GetAppsForDate(int year, int month,
                                                                         int day) const
{
    std::vector<DailyAppTrafficEntry> result;
    if (!IsValidDate(year, month, day))
        return result;
    const auto it = m_days.find(FormatDateKey(year, month, day));
    if (it == m_days.end())
        return result;
    result.reserve(it->second.size());
    for (const auto& kv : it->second)
    {
        if (kv.second.up_bytes == 0 && kv.second.down_bytes == 0)
            continue;
        DailyAppTrafficEntry e;
        e.app_name = kv.first;
        e.up_bytes = kv.second.up_bytes;
        e.down_bytes = kv.second.down_bytes;
        result.push_back(std::move(e));
    }
    std::sort(result.begin(), result.end(),
              [](const DailyAppTrafficEntry& a, const DailyAppTrafficEntry& b) {
                  if (a.TotalBytes() != b.TotalBytes())
                      return a.TotalBytes() > b.TotalBytes();
                  return a.app_name < b.app_name;
              });
    return result;
}

std::pair<uint64_t, uint64_t> CAppHistoryTrafficFile::GetTrackedTotalsForDate(int year, int month,
                                                                              int day) const
{
    if (!IsValidDate(year, month, day))
        return { 0, 0 };
    const auto it = m_days.find(FormatDateKey(year, month, day));
    if (it == m_days.end())
        return { 0, 0 };
    uint64_t up = 0;
    uint64_t down = 0;
    for (const auto& kv : it->second)
    {
        up += kv.second.up_bytes;
        down += kv.second.down_bytes;
    }
    return { up, down };
}

std::vector<AppHistoryDate> CAppHistoryTrafficFile::GetDates() const
{
    std::vector<AppHistoryDate> out;
    out.reserve(m_days.size());
    for (auto it = m_days.rbegin(); it != m_days.rend(); ++it)
    {
        int y = 0, m = 0, d = 0;
        if (ParseDateKey(it->first, y, m, d))
        {
            out.push_back(AppHistoryDate{ y, m, d });
        }
    }
    return out;
}

bool CAppHistoryTrafficFile::HasDate(int year, int month, int day) const
{
    if (!IsValidDate(year, month, day))
        return false;
    const auto it = m_days.find(FormatDateKey(year, month, day));
    return it != m_days.end() && !it->second.empty();
}

bool CAppHistoryTrafficFile::ExportDetailedCsv(const std::wstring& csv_path) const
{
    std::ofstream ofs(csv_path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open())
        return false;
    ofs << "Date,Application,Upload_Bytes,Download_Bytes,Total_Bytes,Share_Percent\n";
    for (const auto& d : GetDates())
    {
        const auto apps = GetAppsForDate(d.year, d.month, d.day);
        const auto totals = GetTrackedTotalsForDate(d.year, d.month, d.day);
        const uint64_t total_sum = totals.first + totals.second;
        const std::string date_str = FormatDateKey(d.year, d.month, d.day);
        for (const auto& entry : apps)
        {
            const double pct =
                (total_sum > 0)
                    ? (100.0 * static_cast<double>(entry.TotalBytes()) /
                       static_cast<double>(total_sum))
                    : 0.0;
            ofs << date_str << ',' << EscapeCsvField(entry.app_name) << ',' << entry.up_bytes
                << ',' << entry.down_bytes << ',' << entry.TotalBytes() << ','
                << std::fixed << std::setprecision(2) << pct << '\n';
        }
    }
    return ofs.good();
}

void CAppHistoryTrafficFile::ClearDate(int year, int month, int day)
{
    if (!IsValidDate(year, month, day))
        return;
    m_days.erase(FormatDateKey(year, month, day));
}

void CAppHistoryTrafficFile::Clear()
{
    m_days.clear();
}
