#include "renderer.hpp"

#include <GLES3/gl3.h>
#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

#define GLES_FUNCTIONS(X) \
    X(glGetString) X(glGetIntegerv) X(glGetError) X(glViewport) X(glClearColor) X(glClear) \
    X(glEnable) X(glCreateShader) X(glShaderSource) X(glCompileShader) X(glGetShaderiv) \
    X(glGetShaderInfoLog) X(glDeleteShader) X(glCreateProgram) X(glAttachShader) \
    X(glLinkProgram) X(glGetProgramiv) X(glGetProgramInfoLog) X(glDeleteProgram) \
    X(glUseProgram) X(glGetUniformLocation) X(glUniformMatrix4fv) X(glUniform3f) \
    X(glUniform2f) X(glGenVertexArrays) X(glBindVertexArray) X(glDeleteVertexArrays) \
    X(glGenBuffers) X(glBindBuffer) X(glBufferData) X(glDeleteBuffers) \
    X(glEnableVertexAttribArray) X(glVertexAttribPointer) X(glDrawArrays) X(glReadPixels)

struct Gl {
#define DECLARE(name) decltype(&::name) name = nullptr;
    GLES_FUNCTIONS(DECLARE)
#undef DECLARE

    Gl() {
#define LOAD(name) name = load<decltype(name)>(#name);
        GLES_FUNCTIONS(LOAD)
#undef LOAD
    }

    template<class Function>
    static Function load(const char* name) {
        const auto address = SDL_GL_GetProcAddress(name);
        if (!address) {
            throw std::runtime_error(std::string("GLES 함수 로드 실패: ") + name);
        }
        return reinterpret_cast<Function>(address);
    }
};

#undef GLES_FUNCTIONS

using Matrix = std::array<float, 16>;

Matrix perspective(float aspect) {
    constexpr float near = 0.08f;
    constexpr float far = 175.0f;
    const float focal = 1.0f / std::tan(0.54f);
    return {focal / aspect, 0, 0, 0, 0, focal, 0, 0,
            0, 0, (far + near) / (near - far), -1,
            0, 0, 2 * far * near / (near - far), 0};
}

Matrix viewFrom(Vec3 eye, Vec3 target) {
    const Vec3 forward = unit(target - eye);
    const Vec3 right = unit(cross(forward, {0, 1, 0}));
    const Vec3 up = cross(right, forward);
    return {right.x, up.x, -forward.x, 0,
            right.y, up.y, -forward.y, 0,
            right.z, up.z, -forward.z, 0,
            -dot(right, eye), -dot(up, eye), dot(forward, eye), 1};
}

constexpr char vertexSource[] = R"glsl(#version 300 es
layout(location = 0) in vec3 corner;
layout(location = 1) in float shade;
uniform mat4 projection;
uniform mat4 view;
uniform vec3 center;
uniform vec3 extent;
uniform vec2 rotation;
out float light;
out float distanceFromEye;
void main() {
    vec3 local = corner * extent;
    vec3 world = center + vec3(rotation.x * local.x - rotation.y * local.z,
                               local.y, rotation.y * local.x + rotation.x * local.z);
    vec4 cameraPoint = view * vec4(world, 1.0);
    distanceFromEye = -cameraPoint.z;
    light = shade;
    gl_Position = projection * cameraPoint;
}
)glsl";

constexpr char fragmentSource[] = R"glsl(#version 300 es
precision mediump float;
in float light;
in float distanceFromEye;
uniform vec3 color;
uniform vec3 fog;
out vec4 pixel;
void main() {
    float haze = smoothstep(15.0, 97.0, distanceFromEye);
    pixel = vec4(mix(color * light, fog, haze), 1.0);
}
)glsl";

struct Vertex {
    float x, y, z, light;
};

std::array<Vertex, 36> cubeVertices() {
    constexpr Vec3 corners[] = {
        {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f},
        {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
        {-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f},
        {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}
    };
    constexpr int faces[][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 4, 7, 3},
                               {1, 5, 6, 2}, {3, 2, 6, 7}, {0, 1, 5, 4}};
    constexpr float light[] = {0.67f, 0.86f, 0.74f, 0.94f, 1.0f, 0.48f};
    std::array<Vertex, 36> vertices{};
    std::size_t next = 0;
    for (std::size_t face = 0; face < std::size(faces); ++face) {
        for (int index : {0, 1, 2, 0, 2, 3}) {
            const Vec3 point = corners[faces[face][index]];
            vertices[next++] = {point.x, point.y, point.z, light[face]};
        }
    }
    return vertices;
}

GLuint compile(const Gl& gl, GLenum type, const char* source) {
    const GLuint shader = gl.glCreateShader(type);
    gl.glShaderSource(shader, 1, &source, nullptr);
    gl.glCompileShader(shader);
    GLint success = GL_FALSE;
    gl.glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success != GL_TRUE) {
        std::array<char, 2048> log{};
        gl.glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
        gl.glDeleteShader(shader);
        throw std::runtime_error(std::string("GLES 셰이더 컴파일 실패: ") + log.data());
    }
    return shader;
}

GLuint makeProgram(const Gl& gl) {
    const GLuint vertex = compile(gl, GL_VERTEX_SHADER, vertexSource);
    GLuint fragment = 0;
    try {
        fragment = compile(gl, GL_FRAGMENT_SHADER, fragmentSource);
    } catch (...) {
        gl.glDeleteShader(vertex);
        throw;
    }
    const GLuint program = gl.glCreateProgram();
    gl.glAttachShader(program, vertex);
    gl.glAttachShader(program, fragment);
    gl.glLinkProgram(program);
    gl.glDeleteShader(vertex);
    gl.glDeleteShader(fragment);
    GLint success = GL_FALSE;
    gl.glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success != GL_TRUE) {
        std::array<char, 2048> log{};
        gl.glGetProgramInfoLog(program, static_cast<GLsizei>(log.size()), nullptr, log.data());
        gl.glDeleteProgram(program);
        throw std::runtime_error(std::string("GLES 셰이더 링크 실패: ") + log.data());
    }
    return program;
}

struct Box {
    Vec3 center, extent, color;
};

constexpr Vec3 sky{0.66f, 0.74f, 0.82f};
constexpr Vec3 gold{0.98f, 0.63f, 0.24f};
constexpr Box skyline[] = {
    {{-22, -8, -18}, {12, 23, 13}, {0.39f, 0.49f, 0.59f}},
    {{-9, -9, -28}, {9, 28, 9}, {0.46f, 0.55f, 0.63f}},
    {{4, -9, -32}, {11, 26, 12}, {0.32f, 0.46f, 0.56f}},
    {{17, -7, -24}, {10, 23, 11}, {0.40f, 0.50f, 0.63f}},
    {{32, -6, -37}, {12, 33, 13}, {0.48f, 0.56f, 0.66f}},
    {{21, -10, -5}, {11, 19, 12}, {0.45f, 0.53f, 0.62f}},
    {{-26, -11, 8}, {14, 24, 13}, {0.42f, 0.56f, 0.61f}},
    {{-30, -3, -49}, {13, 25, 12}, {0.45f, 0.53f, 0.63f}},
    {{-2, -4, -56}, {14, 21, 13}, {0.51f, 0.59f, 0.69f}},
    {{15, -5, -52}, {9, 24, 11}, {0.48f, 0.58f, 0.65f}},
    {{-12, -11, 24}, {12, 25, 12}, {0.47f, 0.54f, 0.64f}}
};

} // namespace

struct Renderer::Graphics {
    Gl gl;
    GLuint program = 0, vao = 0, vbo = 0;
    GLint projection = -1, view = -1, center = -1, extent = -1, color = -1, rotation = -1;
    int width = 0, height = 0;

    Graphics() {
        GLint major = 0, minor = 0;
        gl.glGetIntegerv(GL_MAJOR_VERSION, &major);
        gl.glGetIntegerv(GL_MINOR_VERSION, &minor);
        const auto* version = reinterpret_cast<const char*>(gl.glGetString(GL_VERSION));
        const auto* device = reinterpret_cast<const char*>(gl.glGetString(GL_RENDERER));
        if (major < 3 || !version || !device ||
            std::string(version).find("OpenGL ES") == std::string::npos ||
            std::string(device).find("ANGLE") == std::string::npos) {
            throw std::runtime_error("ANGLE 기반 OpenGL ES 3.0 이상이 필요합니다.");
        }
        SDL_Log("GLES %d.%d | %s | %s", major, minor, version, device);

        program = makeProgram(gl);
        gl.glUseProgram(program);
        projection = gl.glGetUniformLocation(program, "projection");
        view = gl.glGetUniformLocation(program, "view");
        center = gl.glGetUniformLocation(program, "center");
        extent = gl.glGetUniformLocation(program, "extent");
        color = gl.glGetUniformLocation(program, "color");
        rotation = gl.glGetUniformLocation(program, "rotation");
        gl.glUniform3f(gl.glGetUniformLocation(program, "fog"), sky.x, sky.y, sky.z);

        const auto vertices = cubeVertices();
        gl.glGenVertexArrays(1, &vao);
        gl.glBindVertexArray(vao);
        gl.glGenBuffers(1, &vbo);
        gl.glBindBuffer(GL_ARRAY_BUFFER, vbo);
        gl.glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
        gl.glEnableVertexAttribArray(0);
        gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        gl.glEnableVertexAttribArray(1);
        gl.glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                 reinterpret_cast<const void*>(offsetof(Vertex, light)));
        gl.glClearColor(sky.x, sky.y, sky.z, 1.0f);
        gl.glEnable(GL_DEPTH_TEST);
    }

    ~Graphics() {
        gl.glDeleteBuffers(1, &vbo);
        gl.glDeleteVertexArrays(1, &vao);
        gl.glDeleteProgram(program);
    }

    void box(const Box& box, float heading = 0) const {
        gl.glUniform3f(center, box.center.x, box.center.y, box.center.z);
        gl.glUniform3f(extent, box.extent.x, box.extent.y, box.extent.z);
        gl.glUniform3f(color, box.color.x, box.color.y, box.color.z);
        gl.glUniform2f(rotation, std::cos(heading), std::sin(heading));
        gl.glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    void drawSkyline() const {
        box({{0, -28, -12}, {155, 1, 140}, {0.32f, 0.37f, 0.43f}});
        for (const Box& building : skyline) {
            box(building);
            const Vec3 top = building.center + Vec3{0, building.extent.y * 0.5f, 0};
            box({top + Vec3{0, 0.14f, 0}, {building.extent.x + 0.3f, 0.28f, building.extent.z + 0.3f},
                 {0.61f, 0.67f, 0.72f}});
            for (float y = top.y - 1.8f; y > top.y - 17.0f; y -= 2.1f) {
                box({{top.x, y, top.z + building.extent.z * 0.5f}, {building.extent.x - 0.8f, 0.66f, 0.035f},
                     {0.30f, 0.41f, 0.51f}});
            }
        }
    }

    void drawRoof() const {
        box({{0, -11.0f, 0}, {roofHalfWidth * 2 - 0.5f, 21, roofHalfDepth * 2 - 0.5f},
             {0.24f, 0.34f, 0.43f}});
        box({{0, -0.25f, 0}, {roofHalfWidth * 2, 0.5f, roofHalfDepth * 2},
             {0.32f, 0.40f, 0.47f}});
        for (int tile = -3; tile <= 3; ++tile) {
            box({{tile * 2.0f, 0.005f, 0}, {0.024f, 0.01f, 13.0f}, {0.41f, 0.49f, 0.55f}});
        }
        for (int tile = -2; tile <= 2; ++tile) {
            box({{0, 0.006f, tile * 2.0f + 0.8f}, {15.0f, 0.012f, 0.024f}, {0.41f, 0.49f, 0.55f}});
        }
        for (float side : {-1.0f, 1.0f}) {
            box({{side * 7.45f, 0.015f, 0}, {0.13f, 0.03f, 13.0f}, gold});
            box({{0, 0.015f, side * 6.5f}, {15.0f, 0.03f, 0.13f}, gold});
        }
        for (int dash = 0; dash < 7; ++dash) {
            box({{0, 0.018f, -5.4f + dash * 1.65f}, {0.09f, 0.036f, 0.76f}, {0.73f, 0.81f, 0.83f}});
        }
    }

    void drawPlayer(const Game& game) const {
        const Vec3 at = game.position;
        if (at.y >= 0 && std::abs(at.x) < roofHalfWidth - 0.45f &&
            std::abs(at.z) < roofHalfDepth - 0.33f) {
            box({{at.x, 0.023f, at.z}, {0.9f, 0.01f, 0.66f}, {0.21f, 0.29f, 0.35f}}, game.facing);
        }
        const Vec3 right{std::cos(game.facing), 0, std::sin(game.facing)};
        const Vec3 facing{std::sin(game.facing), 0, -std::cos(game.facing)};
        box({at + Vec3{0, 1.08f, 0}, {0.53f, 0.65f, 0.37f}, {0.13f, 0.73f, 0.68f}}, game.facing);
        box({at + Vec3{0, 1.58f, 0}, {0.36f, 0.37f, 0.34f}, {0.96f, 0.83f, 0.65f}}, game.facing);
        box({at + Vec3{0, 1.62f, 0} + facing * 0.17f, {0.33f, 0.12f, 0.04f},
             {0.16f, 0.27f, 0.34f}}, game.facing);
        for (float side : {-1.0f, 1.0f}) {
            box({at + Vec3{0, 0.38f, 0} + right * (side * 0.145f),
                 {0.22f, 0.73f, 0.24f}, {0.18f, 0.26f, 0.37f}}, game.facing);
            box({at + Vec3{0, 1.01f, 0} + right * (side * 0.34f),
                 {0.15f, 0.49f, 0.19f}, {0.26f, 0.83f, 0.75f}}, game.facing);
        }
    }
};

Renderer::Renderer() : graphics_(std::make_unique<Graphics>()) {}
Renderer::~Renderer() = default;

bool Renderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    auto& g = *graphics_;
    if (width != g.width || height != g.height) {
        g.width = width;
        g.height = height;
        g.gl.glViewport(0, 0, width, height);
        const auto matrix = perspective(static_cast<float>(width) / static_cast<float>(height));
        g.gl.glUniformMatrix4fv(g.projection, 1, GL_FALSE, matrix.data());
    }
    return true;
}

void Renderer::draw(const Game& game, const Camera& camera) {
    auto& g = *graphics_;
    const auto matrix = viewFrom(camera.eye(game), camera.target(game));
    g.gl.glUniformMatrix4fv(g.view, 1, GL_FALSE, matrix.data());
    g.gl.glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    g.drawSkyline();
    g.drawRoof();
    g.drawPlayer(game);
}

void Renderer::capture(const char* path) const {
    const auto& g = *graphics_;
    const int pitch = g.width * 4;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(pitch) * g.height);
    g.gl.glReadPixels(0, 0, g.width, g.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    if (g.gl.glGetError() != GL_NO_ERROR) {
        throw std::runtime_error("GLES 프레임을 읽지 못했습니다.");
    }
    const auto rowBytes = static_cast<std::size_t>(pitch);
    bool hasScene = false;
    for (std::size_t i = 4; i < pixels.size(); i += 4) {
        if (pixels[i] != pixels[0] || pixels[i + 1] != pixels[1] || pixels[i + 2] != pixels[2]) {
            hasScene = true;
            break;
        }
    }
    if (!hasScene) {
        throw std::runtime_error("GLES 프레임에서 장면을 찾을 수 없습니다.");
    }
    for (int y = 0; y < g.height / 2; ++y) {
        auto top = pixels.begin() + y * rowBytes;
        auto bottom = pixels.begin() + (g.height - 1 - y) * rowBytes;
        std::swap_ranges(top, top + rowBytes, bottom);
    }
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> image(
        SDL_CreateSurfaceFrom(g.width, g.height, SDL_PIXELFORMAT_RGBA32, pixels.data(), pitch),
        SDL_DestroySurface);
    if (!image || !SDL_SaveBMP(image.get(), path)) {
        throw std::runtime_error(std::string("화면 저장 실패: ") + SDL_GetError());
    }
}
