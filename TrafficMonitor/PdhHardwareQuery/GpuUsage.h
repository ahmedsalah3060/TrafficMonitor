#pragma once
#include "PdhQuery.h"

class CPdhGPUUsage : public CPdhQuery
{
public:
    CPdhGPUUsage();
    ~CPdhGPUUsage();

    bool GetGpuUsage(/*out*/ int& usage);

};
