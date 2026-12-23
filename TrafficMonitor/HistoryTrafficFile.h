#pragma once
#include "CommonData.h"
class CHistoryTrafficFile
{
public:
	CHistoryTrafficFile(const wstring& file_path);
	~CHistoryTrafficFile();

	void Save() const;
	void SaveTodayOnly() const;
	void Load();
	void LoadSize();
	void Merge(const CHistoryTrafficFile& history_traffic, bool ignore_same_data = false);
	void OnDateChanged();

	const wstring& GetFilePath() const { return m_file_path; }
	const void SetFilePath(const wstring& file_path) { m_file_path = file_path; }
	
	deque<HistoryTraffic>& GetTraffics() { if (m_cache_dirty) UpdateCache(); return m_traffics_cache; }
	const deque<HistoryTraffic>& GetTraffics() const { if (m_cache_dirty) UpdateCache(); return m_traffics_cache; }
	
	HistoryTraffic& GetTodayTraffic() { return m_today_traffic; }
	const HistoryTraffic& GetTodayTraffic() const { return m_today_traffic; }
	
	const list<HistoryTraffic>& GetHistoryTraffics() const { return m_history_traffics; }
	
	__int64 GetTodayUpTraffic() const { return m_today_up_traffic; }
	__int64 GetTodayDownTraffic() const { return m_today_down_traffic; }
	size_t Size() const { return m_size; }

private:
	void MormalizeData();
	bool IsTodayRecord() const;
	void UpdateCache() const;
	void WriteTrafficRecord(ofstream& file, const HistoryTraffic& traffic) const;
	HistoryTraffic CreateTodayTraffic() const;
	void InvalidateCache() const { m_cache_dirty = true; }

private:
	wstring m_file_path;
	HistoryTraffic m_today_traffic;
	list<HistoryTraffic> m_history_traffics;
	mutable deque<HistoryTraffic> m_traffics_cache;
	mutable bool m_cache_dirty{ true };
	__int64 m_today_up_traffic{};
	__int64 m_today_down_traffic{};
	size_t m_size{};
};

