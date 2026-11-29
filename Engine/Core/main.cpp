#include <SDL3/SDL.h>
#include <iostream>

#include "Renderer/Camera.h"
#include "Renderer/Renderer.h"

int main(int /*argc*/, char* /*argv*/[])
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    SDL_Window* window = SDL_CreateWindow(
        "ASHBURN Engine 0.0.4",
        1280,
        720,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
    );

    if (!window)
    {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glContext = SDL_GL_CreateContext(window);
    if (!glContext)
    {
        std::cerr << "SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_GL_MakeCurrent(window, glContext);
    SDL_GL_SetSwapInterval(1);

    // Capture mouse for FPS-style free look
    bool mouseCaptured = true;
    SDL_SetWindowRelativeMouseMode(window, mouseCaptured);

    Ashburn::Renderer renderer;
    if (!renderer.Initialize())
    {
        SDL_GL_DestroyContext(glContext);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    Ashburn::Camera camera(glm::vec3(0.0f, 0.0f, 4.5f));

    std::cout << "=============================\n";
    std::cout << "     ASHBURN ENGINE\n";
    std::cout << "=============================\n";
    std::cout << "Engine Version: 0.0.4\n";
    std::cout << "Controls: WASD = Move | Q/E = Down/Up | Mouse = Look | Tab = Toggle Cursor | Esc = Quit\n";

    bool running = true;
    SDL_Event event{};
    Uint64 lastCounter = SDL_GetPerformanceCounter();
    const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());

    while (running)
    {
        // Compute frame deltaTime in seconds
        Uint64 currentCounter = SDL_GetPerformanceCounter();
        float deltaTime = static_cast<float>(static_cast<double>(currentCounter - lastCounter) / perfFreq);
        lastCounter = currentCounter;

        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT)
            {
                running = false;
            }
            else if (event.type == SDL_EVENT_WINDOW_RESIZED)
            {
                renderer.OnResize(event.window.data1, event.window.data2);
            }
            else if (event.type == SDL_EVENT_KEY_DOWN)
            {
                if (event.key.key == SDLK_ESCAPE)
                {
                    running = false;
                }
                else if (event.key.key == SDLK_TAB)
                {
                    mouseCaptured = !mouseCaptured;
                    SDL_SetWindowRelativeMouseMode(window, mouseCaptured);
                }
            }
            else if (event.type == SDL_EVENT_MOUSE_MOTION && mouseCaptured)
            {
                // Invert Y offset because screen Y goes downward while 3D pitch goes upward
                camera.ProcessMouseMovement(event.motion.xrel, -event.motion.yrel);
            }
        }

        // Smooth continuous keyboard movement
        const bool* keyState = SDL_GetKeyboardState(nullptr);
        if (keyState[SDL_SCANCODE_W]) camera.ProcessKeyboard(Ashburn::CameraMovement::Forward, deltaTime);
        if (keyState[SDL_SCANCODE_S]) camera.ProcessKeyboard(Ashburn::CameraMovement::Backward, deltaTime);
        if (keyState[SDL_SCANCODE_A]) camera.ProcessKeyboard(Ashburn::CameraMovement::Left, deltaTime);
        if (keyState[SDL_SCANCODE_D]) camera.ProcessKeyboard(Ashburn::CameraMovement::Right, deltaTime);
        if (keyState[SDL_SCANCODE_E]) camera.ProcessKeyboard(Ashburn::CameraMovement::Up, deltaTime);
        if (keyState[SDL_SCANCODE_Q]) camera.ProcessKeyboard(Ashburn::CameraMovement::Down, deltaTime);

        renderer.BeginFrame();
        renderer.Draw(camera);
        renderer.EndFrame();

        SDL_GL_SwapWindow(window);
    }

    renderer.Shutdown();
    SDL_GL_DestroyContext(glContext);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}