#include <SDL3/SDL.h>
#include <iostream>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "Renderer/Camera.h"
#include "Renderer/Renderer.h"

namespace
{
    struct AppContext
    {
        SDL_Window* Window = nullptr;
        SDL_GLContext GlContext = nullptr;
        Ashburn::Renderer Renderer;
        Ashburn::Camera Camera{ glm::vec3(0.0f, 0.0f, 4.5f) };
        bool Running = true;
    };

    void MainLoopStep(void* userData)
    {
        auto* app = static_cast<AppContext*>(userData);
        if (!app->Running)
        {
#ifdef __EMSCRIPTEN__
            emscripten_cancel_main_loop();
#endif
            return;
        }

        SDL_Event event{};
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT)
            {
                app->Running = false;
            }
            else if (event.type == SDL_EVENT_WINDOW_RESIZED)
            {
                app->Renderer.OnResize(event.window.data1, event.window.data2);
            }
        }

        app->Renderer.BeginFrame();
        app->Renderer.Draw(app->Camera);
        app->Renderer.EndFrame();

        SDL_GL_SwapWindow(app->Window);
    }
}

int main(int /*argc*/, char* /*argv*/[])
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    AppContext app{};
    app.Window = SDL_CreateWindow(
        "MAHARATHI - Kurukshetra Duel",
        1280,
        720,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
    );

    if (!app.Window)
    {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    app.GlContext = SDL_GL_CreateContext(app.Window);
    if (!app.GlContext)
    {
        std::cerr << "SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(app.Window);
        SDL_Quit();
        return 1;
    }

    SDL_GL_MakeCurrent(app.Window, app.GlContext);
    SDL_GL_SetSwapInterval(1);

    if (!app.Renderer.Initialize())
    {
        SDL_GL_DestroyContext(app.GlContext);
        SDL_DestroyWindow(app.Window);
        SDL_Quit();
        return 1;
    }

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(MainLoopStep, &app, 0, true);
#else
    while (app.Running)
    {
        MainLoopStep(&app);
    }

    app.Renderer.Shutdown();
    SDL_GL_DestroyContext(app.GlContext);
    SDL_DestroyWindow(app.Window);
    SDL_Quit();
#endif

    return 0;
}