#pragma once
#include <vector>
class CTaskbarHelper
{
public:
    static void GetAllSecondaryDisplayTaskbar(std::vector<HWND>& secondary_taskbars);

    static int GetDisplayNum();

    static int GetSecondaryTaskbarNum();
};

