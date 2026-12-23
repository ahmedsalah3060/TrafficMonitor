#include "stdafx.h"
#include "HistoryTrafficFile.h"
#include "Common.h"

CHistoryTrafficFile::CHistoryTrafficFile(const wstring& file_path)
	: m_file_path(file_path)
{
}

CHistoryTrafficFile::~CHistoryTrafficFile()
{
}

HistoryTraffic CHistoryTrafficFile::CreateTodayTraffic() const
{
	SYSTEMTIME current_time;
	GetLocalTime(&current_time);
	HistoryTraffic today_traffic;
	today_traffic.year = current_time.wYear;
	today_traffic.month = current_time.wMonth;
	today_traffic.day = current_time.wDay;
	today_traffic.up_kBytes = 0;
	today_traffic.down_kBytes = 0;
	today_traffic.mixed = false;
	return today_traffic;
}

void CHistoryTrafficFile::WriteTrafficRecord(ofstream& file, const HistoryTraffic& traffic) const
{
	char buff[64];
	if (traffic.mixed)
	{
		sprintf_s(buff, "%.4d/%.2d/%.2d %llu", traffic.year, traffic.month, 
			traffic.day, traffic.down_kBytes);
	}
	else
	{
		sprintf_s(buff, "%.4d/%.2d/%.2d %llu/%llu", traffic.year, traffic.month, 
			traffic.day, traffic.up_kBytes, traffic.down_kBytes);
	}
	file << buff << "\n";
}

void CHistoryTrafficFile::UpdateCache() const
{
	m_traffics_cache.clear();
	m_traffics_cache.push_front(m_today_traffic);
	m_traffics_cache.insert(m_traffics_cache.end(), m_history_traffics.begin(), m_history_traffics.end());
	m_cache_dirty = false;
}

void CHistoryTrafficFile::Save() const
{
	ofstream file{ m_file_path };
	if (!file.is_open())
	{
		return;
	}

	char buff[64];
	
	size_t total_size = 1 + m_history_traffics.size();
	sprintf_s(buff, "lines: \"%u\"", static_cast<unsigned int>(total_size));
	file << buff << "\n";

	WriteTrafficRecord(file, m_today_traffic);

	for (const auto& history_traffic : m_history_traffics)
	{
		WriteTrafficRecord(file, history_traffic);
	}

	file.close();
}

bool CHistoryTrafficFile::IsTodayRecord() const
{
	SYSTEMTIME current_time;
	GetLocalTime(&current_time);
	
	return (m_today_traffic.year == current_time.wYear &&
			m_today_traffic.month == current_time.wMonth &&
			m_today_traffic.day == current_time.wDay);
}

void CHistoryTrafficFile::SaveTodayOnly() const
{
	
	if (!IsTodayRecord())
	{
		Save();
		return;
	}

	if (!CCommon::FileExist(m_file_path.c_str()))
	{
		Save();
		return;
	}

	vector<string> remaining_lines;
	ifstream in_file{ m_file_path };
	if (in_file.is_open())
	{
		string line;
		int line_num = 0;
		while (std::getline(in_file, line))
		{
			line_num++;
			if (line_num > 2)
			{
				remaining_lines.push_back(line);
			}
		}
		in_file.close();
	}

	ofstream out_file{ m_file_path };
	if (!out_file.is_open())
	{
		return;
	}

	size_t total_size = 1 + m_history_traffics.size();
	char buff[64];
	sprintf_s(buff, "lines: \"%u\"", static_cast<unsigned int>(total_size));
	out_file << buff << "\n";

	WriteTrafficRecord(out_file, m_today_traffic);

	for (const auto& line : remaining_lines)
	{
		out_file << line << "\n";
	}

	out_file.close();
}

void CHistoryTrafficFile::Load()
{
	m_today_traffic = HistoryTraffic{};
	m_history_traffics.clear();
	InvalidateCache();

	ifstream file{ m_file_path };
	string current_line, temp;
	HistoryTraffic traffic;
	bool is_first_data_line = true;
	
	if (CCommon::FileExist(m_file_path.c_str()))
	{
		std::getline(file, current_line);
		
		while (!file.eof())
		{
			std::getline(file, current_line);

			if (current_line.size() < 12)
			{
				continue;
			}
			temp = current_line.substr(0, 4);
			traffic.year = atoi(temp.c_str());
			if (traffic.year < 1900 || traffic.year > 3000)
			{
				continue;
			}
			temp = current_line.substr(5, 2);
			traffic.month = atoi(temp.c_str());
			if (traffic.month < 1 || traffic.month > 12)
			{
				continue;
			}
			temp = current_line.substr(8, 2);
			traffic.day = atoi(temp.c_str());
			if (traffic.day < 1 || traffic.day > 31)
			{
				continue;
			}

			size_t separator_index = current_line.find(L'/', 11);
			traffic.mixed = (separator_index == wstring::npos);
			if (traffic.mixed)
			{
				temp = current_line.substr(11);
				traffic.down_kBytes = atoll(temp.c_str());
				traffic.up_kBytes = 0;
			}
			else
			{
				temp = current_line.substr(11, separator_index - 11);
				traffic.up_kBytes = atoll(temp.c_str());
				temp = current_line.substr(separator_index + 1);
				traffic.down_kBytes = atoll(temp.c_str());
			}
			
			if (traffic.year > 0 && traffic.month > 0 && traffic.day > 0 && traffic.kBytes() > 0)
			{
				if (is_first_data_line)
				{
					m_today_traffic = traffic;
					is_first_data_line = false;
				}
				else
				{
					m_history_traffics.push_back(traffic);
				}
			}
		}
	}

	MormalizeData();
}

void CHistoryTrafficFile::LoadSize()
{
	ifstream file{ m_file_path };
	string current_line, temp;
	if (CCommon::FileExist(m_file_path.c_str()))
	{
		std::getline(file, current_line);
		size_t index = current_line.find("lines:");
		if (index != wstring::npos)
		{
			index = current_line.find("\"", index + 6);
			size_t index1 = current_line.find("\"", index + 1);
			temp = current_line.substr(index + 1, index1 - index - 1);
			m_size = atoll(temp.c_str());
		}
	}
}

void CHistoryTrafficFile::Merge(const CHistoryTrafficFile& history_traffic, bool ignore_same_data)
{
	HistoryTraffic today_traffic = CreateTodayTraffic();

	if (HistoryTraffic::DateEqual(m_today_traffic, history_traffic.m_today_traffic))
	{
		if (ignore_same_data)
		{
			if (history_traffic.m_today_traffic.up_kBytes > m_today_traffic.up_kBytes)
			{
				m_today_traffic.up_kBytes = history_traffic.m_today_traffic.up_kBytes;
			}
			if (history_traffic.m_today_traffic.down_kBytes > m_today_traffic.down_kBytes)
			{
				m_today_traffic.down_kBytes = history_traffic.m_today_traffic.down_kBytes;
			}
		}
		else
		{
			m_today_traffic.up_kBytes += history_traffic.m_today_traffic.up_kBytes;
			m_today_traffic.down_kBytes += history_traffic.m_today_traffic.down_kBytes;
		}
	}

	for (const HistoryTraffic& traffic : history_traffic.m_history_traffics)
	{
		if (HistoryTraffic::DateGreater(traffic, today_traffic))
		{
			continue;
		}

		if (ignore_same_data)
		{
			auto it = std::find_if(m_history_traffics.begin(), m_history_traffics.end(),
				[&traffic](const HistoryTraffic& existing) {
					return HistoryTraffic::DateEqual(existing, traffic);
				});
			if (it != m_history_traffics.end())
			{
				continue;
			}
		}
		m_history_traffics.push_back(traffic);
	}
	
	MormalizeData();
	InvalidateCache();
}

void CHistoryTrafficFile::OnDateChanged()
{
	
	if (m_today_traffic.kBytes() > 0)
	{
		m_history_traffics.push_front(m_today_traffic);
		if (m_history_traffics.size() >= 2)
		{
			m_history_traffics.sort(HistoryTraffic::DateGreater);
		}
	}
	
	m_today_traffic = CreateTodayTraffic();
	
	m_today_up_traffic = 0;
	m_today_down_traffic = 0;
	m_size = 1 + m_history_traffics.size();
	InvalidateCache();
}

void CHistoryTrafficFile::MormalizeData()
{
	HistoryTraffic today_traffic = CreateTodayTraffic();

	if (m_history_traffics.size() >= 2)
	{
		m_history_traffics.sort(HistoryTraffic::DateGreater);

		auto it = m_history_traffics.begin();
		while (it != m_history_traffics.end())
		{
			auto next_it = it;
			++next_it;
			if (next_it != m_history_traffics.end() && HistoryTraffic::DateEqual(*it, *next_it))
			{
				it->up_kBytes += next_it->up_kBytes;
				it->down_kBytes += next_it->down_kBytes;
				m_history_traffics.erase(next_it);
			}
			else
			{
				++it;
			}
		}
	}

	if (!m_history_traffics.empty())
	{
		auto it = m_history_traffics.begin();
		while (it != m_history_traffics.end())
		{
			if (HistoryTraffic::DateGreater(*it, today_traffic))
			{
				it = m_history_traffics.erase(it);
			}
			else
			{
				++it;
			}
		}
	}

	if (HistoryTraffic::DateGreater(m_today_traffic, today_traffic))
	{
		m_today_traffic = today_traffic;
	}

	auto it = std::find_if(m_history_traffics.begin(), m_history_traffics.end(),
		[&today_traffic](const HistoryTraffic& traffic) {
			return HistoryTraffic::DateEqual(traffic, today_traffic);
		});

	if (it != m_history_traffics.end())
	{
		if (HistoryTraffic::DateEqual(m_today_traffic, today_traffic))
		{
			m_today_traffic.up_kBytes += it->up_kBytes;
			m_today_traffic.down_kBytes += it->down_kBytes;
		}
		else
		{
			m_today_traffic = *it;
		}
		m_history_traffics.erase(it);
	}
	else if (!HistoryTraffic::DateEqual(m_today_traffic, today_traffic))
	{
		if (m_today_traffic.kBytes() > 0)
		{
			m_history_traffics.push_front(m_today_traffic);
			if (m_history_traffics.size() >= 2)
			{
				m_history_traffics.sort(HistoryTraffic::DateGreater);
			}
		}
		m_today_traffic = today_traffic;
	}

	m_today_up_traffic = static_cast<__int64>(m_today_traffic.up_kBytes) * 1024;
	m_today_down_traffic = static_cast<__int64>(m_today_traffic.down_kBytes) * 1024;
	m_today_traffic.mixed = false;

	m_size = 1 + m_history_traffics.size();
	InvalidateCache();
}
