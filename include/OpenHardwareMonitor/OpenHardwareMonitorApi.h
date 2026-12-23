#pragma once
#include <memory>
#include "OpenHardwareMonitorGlobal.h"
#include <map>
#include <string>

namespace OpenHardwareMonitorApi
{
    class IOpenHardwareMonitor
    {
    public:
        virtual void GetHardwareInfo() = 0;
        virtual float CpuTemperature() = 0;
        virtual float GpuTemperature() = 0;
        virtual float HDDTemperature() = 0;
        virtual float MainboardTemperature() = 0;
        virtual float GpuUsage() = 0;
        virtual float CpuFreq() = 0;
        virtual float CpuUsage() = 0;
        virtual const std::map<std::wstring, float>& AllHDDTemperature() = 0;
        virtual const std::map<std::wstring, float>& AllCpuTemperature() = 0;
        virtual const std::map<std::wstring, float>& AllHDDUsage() = 0;

        virtual void SetCpuEnable(bool enable) = 0;
        virtual void SetGpuEnable(bool enable) = 0;
        virtual void SetHddEnable(bool enable) = 0;
        virtual void SetMainboardEnable(bool enable) = 0;
    };

    OPENHARDWAREMONITOR_API std::shared_ptr<IOpenHardwareMonitor> CreateInstance();
    OPENHARDWAREMONITOR_API std::wstring GetErrorMessage();
}
