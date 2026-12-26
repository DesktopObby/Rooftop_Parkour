#include "game.hpp"
#include "renderer.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

void require(bool success, const char* operation) {
    if (!success) {
        throw std::runtime_error(std::string(operation) + ": " + SDL_GetError());
    }
}

struct Sdl {
    Sdl() {
        require(SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL, "1"), "ANGLE EGL 경로 선택 실패");
        require(SDL_Init(SDL_INIT_VIDEO), "SDL 초기화 실패");
    }
    ~Sdl() { SDL_Quit(); }
};

struct Controls {
    Input movement;
    bool looking = false;
    bool running = true;
    bool leftShift = false;
    bool rightShift = false;

    void setLooking(SDL_Window* window, bool enabled) {
        require(SDL_SetWindowRelativeMouseMode(window, enabled), "마우스 캡처 전환 실패");
        looking = enabled;
    }

    void handle(const SDL_Event& event, SDL_Window* window, Game& game, Camera& camera) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            running = false;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            movement = {};
            leftShift = rightShift = false;
            if (looking) {
                setLooking(window, false);
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_RIGHT) {
                setLooking(window, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (looking) {
                camera.turn(event.motion.xrel, event.motion.yrel);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            camera.zoom(event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y);
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            handleKey(event.key, window, game);
            break;
        }
    }

    void handleKey(const SDL_KeyboardEvent& key, SDL_Window* window, Game& game) {
        const bool pressed = key.down && !key.repeat;
        switch (key.scancode) {
        case SDL_SCANCODE_W:
            movement.forward = key.down;
            if (pressed && movement.modified) { game.select(Trick::front); }
            break;
        case SDL_SCANCODE_A:
            movement.left = key.down;
            if (pressed && movement.modified) { game.select(Trick::left); }
            break;
        case SDL_SCANCODE_S:
            movement.backward = key.down;
            if (pressed && movement.modified) { game.select(Trick::back); }
            break;
        case SDL_SCANCODE_D:
            movement.right = key.down;
            if (pressed && movement.modified) { game.select(Trick::right); }
            break;
        case SDL_SCANCODE_LSHIFT:
        case SDL_SCANCODE_RSHIFT: {
            const bool wasModified = movement.modified;
            (key.scancode == SDL_SCANCODE_LSHIFT ? leftShift : rightShift) = key.down;
            movement.modified = leftShift || rightShift;
            if (!wasModified && movement.modified) {
                if (movement.forward) { game.select(Trick::front); }
                else if (movement.backward) { game.select(Trick::back); }
                else if (movement.left) { game.select(Trick::left); }
                else if (movement.right) { game.select(Trick::right); }
            }
            break;
        }
        case SDL_SCANCODE_Q:
            if (pressed) { game.select(Trick::cork); }
            break;
        case SDL_SCANCODE_E:
            if (pressed) { game.select(Trick::gainer); }
            break;
        case SDL_SCANCODE_F:
            if (pressed) { game.select(Trick::webster); }
            break;
        case SDL_SCANCODE_X:
            if (pressed) { game.select(Trick::spin); }
            break;
        case SDL_SCANCODE_SPACE:
            if (key.down && !key.repeat) {
                movement.jump = true;
            }
            break;
        case SDL_SCANCODE_R:
            if (key.down && !key.repeat) {
                game = Game{};
            }
            break;
        case SDL_SCANCODE_ESCAPE:
            if (key.down && !key.repeat) {
                if (looking) {
                    setLooking(window, false);
                } else {
                    running = false;
                }
            }
            break;
        default: break;
        }
    }
};

void pump(Controls& controls, SDL_Window* window, Game& game, Camera& camera) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        controls.handle(event, window, game, camera);
    }
}

void setGlesAttributes() {
    const char* base = SDL_GetBasePath();
    require(base != nullptr, "실행 파일 경로 확인 실패");
    const std::string eglLibrary = std::string(base) + "libEGL.dll";
    const std::string glesLibrary = std::string(base) + "libGLESv2.dll";
    require(SDL_SetHint(SDL_HINT_EGL_LIBRARY, eglLibrary.c_str()), "ANGLE EGL 경로 지정 실패");
    require(SDL_SetHint(SDL_HINT_OPENGL_LIBRARY, glesLibrary.c_str()), "ANGLE GLES 경로 지정 실패");
    require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES),
            "GLES 프로필 설정 실패");
    require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3), "GLES 주 버전 설정 실패");
    require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0), "GLES 부 버전 설정 실패");
    require(SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1), "이중 버퍼 설정 실패");
    require(SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24), "깊이 버퍼 설정 실패");
}

bool drawFrame(Renderer& renderer, SDL_Window* window, const Game& game, const Camera& camera) {
    int width = 0, height = 0;
    require(SDL_GetWindowSizeInPixels(window, &width, &height), "렌더링 크기 조회 실패");
    if (!renderer.resize(width, height)) {
        return false;
    }
    renderer.draw(game, camera);
    return true;
}

void pushKey(SDL_Scancode key, bool down, SDL_WindowID window) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = window;
    event.key.scancode = key;
    event.key.down = down;
    require(SDL_PushEvent(&event), "테스트 키 입력 실패");
}

void pushMouse(Uint32 type, SDL_WindowID window) {
    SDL_Event event{};
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.windowID = window;
        event.motion.xrel = 74;
        event.motion.yrel = 18;
    } else {
        event.button.windowID = window;
        event.button.button = SDL_BUTTON_RIGHT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    }
    require(SDL_PushEvent(&event), "테스트 마우스 입력 실패");
}

void smokeTest(Renderer& renderer, SDL_Window* window, const char* capturePath, const char* trickPath) {
    Game game;
    Camera camera;
    Controls controls;
    const SDL_WindowID id = SDL_GetWindowID(window);
    pump(controls, window, game, camera);
    const auto tick = [&](int steps) {
        for (int i = 0; i < steps; ++i) {
            pump(controls, window, game, camera);
            game.step(controls.movement, camera.yaw);
        }
        if (drawFrame(renderer, window, game, camera)) {
            require(SDL_GL_SwapWindow(window), "GLES 프레임 표시 실패");
        }
    };

    struct MoveCheck {
        SDL_Scancode key;
        Vec3 direction;
    };
    constexpr std::array moves{
        MoveCheck{SDL_SCANCODE_W, {0, 0, -1}},
        MoveCheck{SDL_SCANCODE_A, {-1, 0, 0}},
        MoveCheck{SDL_SCANCODE_S, {0, 0, 1}},
        MoveCheck{SDL_SCANCODE_D, {1, 0, 0}}
    };
    for (const auto& move : moves) {
        const Vec3 before = game.position;
        pushKey(move.key, true, id);
        tick(12);
        pushKey(move.key, false, id);
        tick(1);
        if (dot(game.position - before, move.direction) < 0.5f) {
            throw std::runtime_error("WASD 이동 검증 실패");
        }
    }

    pushKey(SDL_SCANCODE_SPACE, true, id);
    tick(30);
    if (game.grounded || game.position.y < 1.0f) {
        throw std::runtime_error("점프 상승 검증 실패");
    }
    tick(80);
    pushKey(SDL_SCANCODE_SPACE, false, id);
    tick(1);
    if (!game.grounded || game.position.y != 0) {
        throw std::runtime_error("옥상 착지 검증 실패");
    }

    pushMouse(SDL_EVENT_MOUSE_MOTION, id);
    tick(1);
    if (camera.yaw != 0) {
        throw std::runtime_error("우클릭을 누르지 않았는데 카메라가 움직였습니다.");
    }
    pushMouse(SDL_EVENT_MOUSE_BUTTON_DOWN, id);
    tick(1);
    pushMouse(SDL_EVENT_MOUSE_MOTION, id);
    tick(1);
    const float turnedYaw = camera.yaw;
    if (std::abs(turnedYaw) < 0.2f || std::abs(camera.pitch + 0.32f) < 0.04f) {
        throw std::runtime_error("우클릭 카메라 회전 검증 실패");
    }
    pushMouse(SDL_EVENT_MOUSE_BUTTON_UP, id);
    tick(1);
    pushMouse(SDL_EVENT_MOUSE_MOTION, id);
    tick(1);
    if (controls.looking || camera.yaw != turnedYaw) {
        throw std::runtime_error("우클릭 해제 검증 실패");
    }

    pushKey(SDL_SCANCODE_W, true, id);
    tick(39);
    pushKey(SDL_SCANCODE_W, false, id);
    tick(1);
    require(drawFrame(renderer, window, game, camera), "검증 화면이 비어 있습니다");
    renderer.capture(capturePath);
    require(SDL_GL_SwapWindow(window), "최종 검증 프레임 표시 실패");

    game.position = {roofHalfWidth - 0.04f, 0, 0};
    camera.yaw = 0;
    pushKey(SDL_SCANCODE_D, true, id);
    tick(2);
    pushKey(SDL_SCANCODE_D, false, id);
    if (game.grounded || game.position.y >= 0) {
        throw std::runtime_error("옥상 가장자리 낙하 검증 실패");
    }
    tick(210);
    if (!game.grounded || game.position.y != 0 || game.position.x != 0) {
        throw std::runtime_error("낙하 후 재시작 검증 실패");
    }
struct TrickCheck {
        SDL_Scancode key;
        Trick trick;
        bool shift;
    };
    constexpr std::array checks{
        TrickCheck{SDL_SCANCODE_W, Trick::front, true},
        TrickCheck{SDL_SCANCODE_S, Trick::back, true},
        TrickCheck{SDL_SCANCODE_A, Trick::left, true},
        TrickCheck{SDL_SCANCODE_D, Trick::right, true},
        TrickCheck{SDL_SCANCODE_Q, Trick::cork, false},
        TrickCheck{SDL_SCANCODE_E, Trick::gainer, false},
        TrickCheck{SDL_SCANCODE_F, Trick::webster, false},
        TrickCheck{SDL_SCANCODE_X, Trick::spin, false}
    };
    for (const auto& check : checks) {
        game = Game{};
        camera = Camera{};
        if (check.shift) {
            pushKey(SDL_SCANCODE_LSHIFT, true, id);
        }
        pushKey(check.key, true, id);
        tick(1);
        if (game.queued != check.trick || !game.grounded) {
            throw std::runtime_error(std::string(style(check.trick).name) + " 기술 예약 검증 실패");
        }

        pushKey(SDL_SCANCODE_SPACE, true, id);
        tick(35);
        if (game.active != check.trick || game.trickProgress() < 0.4f) {
            throw std::runtime_error(std::string(style(check.trick).name) + " 공중 회전 검증 실패");
        }
        if (trickPath && check.trick == Trick::cork) {
            require(drawFrame(renderer, window, game, camera), "코르크 화면이 비어 있습니다");
            renderer.capture(trickPath);
            require(SDL_GL_SwapWindow(window), "코르크 프레임 표시 실패");
        }

        pushKey(SDL_SCANCODE_SPACE, false, id);
        pushKey(check.key, false, id);
        if (check.shift) {
            pushKey(SDL_SCANCODE_LSHIFT, false, id);
        }
        tick(64);
        if (!game.grounded || game.landed != check.trick || game.active != Trick::none) {
            throw std::runtime_error(std::string(style(check.trick).name) + " 착지 검증 실패");
        }
    }

    pushKey(SDL_SCANCODE_SPACE, true, id);
    tick(9);
    pushKey(SDL_SCANCODE_Q, true, id);
    tick(6);
    if (game.active != Trick::cork || game.grounded) {
        throw std::runtime_error("공중 기술 전환 검증 실패");
    }
    pushKey(SDL_SCANCODE_F, true, id);
    tick(8);
    if (game.active != Trick::cork) {
        throw std::runtime_error("공중 기술 중복 방지 검증 실패");
    }
    SDL_Log("PASS: GLES 3.0, WASD, 점프, 카메라, 추락 후 재시작, 공중 기술 8종과 착지");
}

constexpr const char* windowTitle = "Rooftop Parkour | WASD · SPACE · Shift+WASD · Q E F X";

void play(Renderer& renderer, SDL_Window* window) {
    Game game;
    Camera camera;
    Controls controls;
    Uint64 previous = SDL_GetTicksNS();
    double elapsed = 0;
    std::string title = windowTitle;
    while (controls.running) {
        pump(controls, window, game, camera);
        if (!controls.running) {
            break;
        }
        const Uint64 now = SDL_GetTicksNS();
        elapsed += std::min(static_cast<double>(now - previous) / 1e9, 0.05);
        previous = now;
        while (elapsed >= tickSeconds) {
            game.step(controls.movement, camera.yaw);
            elapsed -= tickSeconds;
        }
        std::string nextTitle = windowTitle;
        if (game.active != Trick::none) {
            nextTitle += std::string(" | ") + style(game.active).name;
        } else if (game.queued != Trick::none) {
            nextTitle += std::string(" | 다음 점프: ") + style(game.queued).name;
        } else if (game.landed != Trick::none) {
            nextTitle += std::string(" | 착지: ") + style(game.landed).name;
        }
        if (title != nextTitle) {
            title = nextTitle;
            SDL_SetWindowTitle(window, title.c_str());
        }
        if (drawFrame(renderer, window, game, camera)) {
            require(SDL_GL_SwapWindow(window), "GLES 프레임 표시 실패");
        }
        SDL_Delay(1);
    }
}

} // namespace

int main(int argc, char* argv[]) {
    const bool testing = (argc == 3 || argc == 4) && std::string_view(argv[1]) == "--smoke-test";
    if (!testing && argc != 1) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "사용법: rooftop_parkour [--smoke-test 화면.bmp [기술.bmp]]");
        return 2;
    }
    try {
        Sdl sdl;
        setGlesAttributes();
        const std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
            SDL_CreateWindow(windowTitle, 1152, 720,
                             SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY),
            SDL_DestroyWindow);
        require(window != nullptr, "SDL 게임 창 생성 실패");
        const std::unique_ptr<SDL_GLContextState, decltype(&SDL_GL_DestroyContext)> context(
            SDL_GL_CreateContext(window.get()), SDL_GL_DestroyContext);
        require(context != nullptr, "ANGLE GLES 3.0 컨텍스트 생성 실패");
        SDL_GL_SetSwapInterval(testing ? 0 : 1);
        Renderer renderer;
        if (testing) {
            smokeTest(renderer, window.get(), argv[2], argc == 4 ? argv[3] : nullptr);
        } else {
            play(renderer, window.get());
        }
        return 0;
    } catch (const std::exception& error) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", error.what());
        return 1;
    }
}
