#include <cstdint>

extern "C" {

__attribute__((visibility("default"))) uint32_t TMGetPluginApiVersion() {
    return 999u;  // Deliberately incompatible ABI version
}

__attribute__((visibility("default"))) void* TMCreatePlugin() {
    return nullptr;
}

}  // extern "C"
