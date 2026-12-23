#pragma once
#include "Common.h"

struct NetWorkConection
{
	int index{};
	string description;
	string description_2;
	unsigned int in_bytes;
	unsigned int out_bytes;
	wstring ip_address{ L"-.-.-.-" };
	wstring subnet_mask{ L"-.-.-.-" };
	wstring default_gateway{ L"-.-.-.-" };
};

class CAdapterCommon
{
public:
	CAdapterCommon();
	~CAdapterCommon();

	static void GetAdapterInfo(vector<NetWorkConection>& adapters);

	static void RefreshIpAddress(vector<NetWorkConection>& adapters);

	static void GetIfTableInfo(vector<NetWorkConection>& adapters, MIB_IFTABLE* pIfTable);

	static void GetAllIfTableInfo(vector<NetWorkConection>& adapters, MIB_IFTABLE* pIfTable);
private:
	static int FindConnectionInIfTable(string connection, MIB_IFTABLE* pIfTable);

	static int FindConnectionInIfTableFuzzy(string connection, MIB_IFTABLE* pIfTable);
};

