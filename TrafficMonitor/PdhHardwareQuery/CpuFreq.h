#pragma once
#include <Pdh.h>
#include <PdhMsg.h>
#include "PdhQuery.h"

class CPdhCpuFreq : public CPdhQuery
{
public:
    CPdhCpuFreq();

    bool GetCpuFreq(float& freq);

private:
    float max_cpu_freq = 0;
};
