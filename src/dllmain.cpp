#include <Windows.h>
#include "misc/xor/xor.h"
#include "core/core.h"
#include "utils/utils.hpp"
#include "auth/auth.h"
#include "misc/memory/memory.h"
#include "menu/renderer/renderer.h"
#include "invoker/invoker.h"
#define DISABLE_LOGGING_CONSOLE

const char* dll_id = "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX";

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpReserved) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        // Phase 1: Install Insert-Hook IMMEDIATELY (before native registration)
        invoker::install_insert_hook();

        // Phase 2: Delayed init via TLS callback workaround
        // Using CreateThread with a small delay to avoid loader-lock issues
        // while keeping off std::thread (detected by anti-cheat)
        CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
            if (!auth::connect(dll_id))
                return -1;

            while (!memory::get_module_a(_("adhesive.dll")))
                Sleep(100);

            // Wait for rage-scripting-five.dll (needed for CfxThread)
            while (!memory::get_module_a(_("rage-scripting-five.dll")))
                Sleep(100);

            // Wait for citizen-resources-gta.dll (needed for OnTick event)
            while (!memory::get_module_a(_("citizen-resources-gta.dll")))
                Sleep(100);

            core::init();
            renderer::hook();

            return 0;
        }, nullptr, 0, nullptr);
    }

    return TRUE;
}
