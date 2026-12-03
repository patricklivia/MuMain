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
#include <fstream>
#include <sstream>
#include <string>

int WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PSTR szCmdLine, int nCmdShow);

namespace
{
// The renderer reads its compiled shaders with std::ifstream from "shaders/", which cannot see
// inside the APK. The APK carries them as assets plus a "shaders/index.txt" list, and SDL's file
// API can read assets, so copy them out into the working directory on every start (they are small,
// and copying each time keeps them in step with the installed APK).
void ExtractShaderAssets()
{
    size_t indexSize = 0;
    void* index = SDL_LoadFile("shaders/index.txt", &indexSize);
    if (index == nullptr)
    {
        SDL_Log("MU Eminence: shaders/index.txt missing from the APK (%s)", SDL_GetError());
        return;
    }

    std::error_code error;
    std::filesystem::create_directories("shaders", error);

    std::istringstream names(std::string(static_cast<const char*>(index), indexSize));
    SDL_free(index);

    int copied = 0;
    for (std::string name; std::getline(names, name);)
    {
        if (!name.empty() && name.back() == '\r')
        {
            name.pop_back();
        }
        if (name.empty())
        {
            continue;
        }

        const std::string assetPath = "shaders/" + name;
        size_t size = 0;
        void* data = SDL_LoadFile(assetPath.c_str(), &size);
        if (data == nullptr)
        {
            SDL_Log("MU Eminence: could not read asset %s (%s)", assetPath.c_str(), SDL_GetError());
            continue;
        }

        std::ofstream out(assetPath, std::ios::binary | std::ios::trunc);
        out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        SDL_free(data);
        copied += out.good() ? 1 : 0;
    }
    SDL_Log("MU Eminence: %d shaders ready", copied);
}
} // namespace

int main(int argc, char* argv[])
{
    // Touch drives the PC UI as a mouse (tap = left click, drag = move).
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    // Keep the game loop (and the connection to the server) running while the app is in the
    // background for a moment; the loop stops drawing until it comes back (Winmain.cpp).
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");

    if (const char* external = SDL_GetAndroidExternalStoragePath(); external != nullptr)
    {
        std::error_code error;
        std::filesystem::current_path(external, error);
        if (error)
        {
            SDL_Log("MU Eminence: could not enter %s (%s)", external, error.message().c_str());
        }
    }

    ExtractShaderAssets();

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
