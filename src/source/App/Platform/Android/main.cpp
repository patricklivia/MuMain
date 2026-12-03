// Android entry point (MU Eminence Mobile).
//
// SDL3's SDLActivity (Java) loads libmain.so and calls SDL_main(), which
// SDL_main.h maps onto this main(). The game bootstrap is the same portable
// WinMain used by Linux/macOS; here we only point the working directory at
// the app's external files dir, where the client Data/ folder is installed
// (Android/data/<package>/files/), so every relative "Data/..." path works
// exactly like on the PC client.
#include "Core/Platform/WinCompat.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <filesystem>
#include <string>

int WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PSTR szCmdLine, int nCmdShow);

int main(int argc, char* argv[])
{
    // Touch drives the PC UI as a mouse (tap = left click, drag = move).
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");

    if (const char* external = SDL_GetAndroidExternalStoragePath(); external != nullptr)
    {
        std::error_code error;
        std::filesystem::current_path(external, error);
        if (error)
        {
            SDL_Log("MU Eminence: could not enter %s (%s)", external, error.message().c_str());
        }
    }

    std::string commandLine;
    for (int index = 1; index < argc; ++index)
    {
        if (!commandLine.empty())
        {
            commandLine += ' ';
        }
        commandLine += argv[index];
    }

    return WinMain(nullptr, nullptr, commandLine.data(), SW_SHOW);
}
