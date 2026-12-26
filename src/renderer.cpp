#include "renderer.hpp"
#include "avatar.hpp"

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
    X(glUniformMatrix3fv) X(glUniform3fv) X(glUniform1i) X(glGenVertexArrays) X(glBindVertexArray) X(glDeleteVertexArrays) \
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
layout(location = 2) in vec3 normal;
uniform mat4 projection;
uniform mat4 view;
uniform vec3 center;
uniform vec3 extent;
uniform mat3 orientation;
out float light;
out float distanceFromEye;
out vec3 worldPoint;
out vec3 localPoint;
out vec3 cubePoint;
flat out vec3 faceNormal;
void main() {
    cubePoint = corner;
    localPoint = corner * extent;
    worldPoint = center + orientation * localPoint;
    faceNormal = orientation * normal;
    vec4 cameraPoint = view * vec4(worldPoint, 1.0);
    distanceFromEye = -cameraPoint.z;
    light = shade;
    gl_Position = projection * cameraPoint;
}
)glsl";

constexpr char fragmentSource[] = R"glsl(#version 300 es
precision highp float;
in float light;
in float distanceFromEye;
in vec3 worldPoint;
in vec3 localPoint;
in vec3 cubePoint;
flat in vec3 faceNormal;
uniform vec3 color;
uniform vec3 fog;
uniform vec3 eye;
uniform int buildingIndex;
uniform int buildingCount;
uniform vec3 buildingMin[16];
uniform vec3 buildingMax[16];
uniform vec3 buildingColor[16];
out vec4 pixel;

vec3 reflectedCity(vec3 origin, vec3 ray) {
    vec3 inverseRay = mix(vec3(-1.0), vec3(1.0), greaterThanEqual(ray, vec3(0.0)))
                      / max(abs(ray), vec3(0.0001));
    float closest = 140.0;
    vec3 hitColor = mix(fog * 0.73, vec3(0.59, 0.72, 0.88), smoothstep(-0.25, 0.48, ray.y));
    for (int building = 0; building < buildingCount; ++building) {
        if (building == buildingIndex) {
            continue;
        }
        vec3 first = (buildingMin[building] - origin) * inverseRay;
        vec3 second = (buildingMax[building] - origin) * inverseRay;
        vec3 nearFace = min(first, second);
        vec3 farFace = max(first, second);
        float entry = max(nearFace.x, max(nearFace.y, nearFace.z));
        float exit = min(farFace.x, min(farFace.y, farFace.z));
        if (entry > 0.0 && entry <= exit && entry < closest) {
            closest = entry;
            vec3 hit = origin + ray * entry;
            float across = nearFace.x > nearFace.z ? hit.z : hit.x;
            vec2 grid = fract(vec2(across / 1.48, (hit.y + 0.3) / 1.68));
            float glass = step(0.15, grid.x) * step(grid.x, 0.85) *
                          step(0.20, grid.y) * step(grid.y, 0.80);
            hitColor = mix(buildingColor[building] * vec3(0.77, 0.86, 0.98),
                           vec3(0.20, 0.33, 0.49), glass * 0.74);
        }
    }
    return hitColor;
}

vec3 facade(vec3 wall) {
    bool zWall = abs(faceNormal.z) > 0.5;
    vec3 tangent = zWall ? vec3(1, 0, 0) : vec3(0, 0, 1);
    float across = dot(localPoint, tangent);
    vec2 grid = vec2(across / 1.48, (localPoint.y + 0.3) / 1.68);
    vec2 cell = floor(grid);
    vec2 pane = fract(grid) - 0.5;
    vec2 edge = vec2(0.395, 0.355) - abs(pane);
    vec2 feather = max(fwidth(grid) * 0.55, vec2(0.003));
    vec2 shape = smoothstep(-feather, feather, edge);
    float windowMask = shape.x * shape.y;
    float facadeEdge = max(abs(dot(cubePoint, tangent)), abs(cubePoint.y));
    windowMask *= 1.0 - smoothstep(0.468, 0.493, facadeEdge);
    if (windowMask <= 0.001) {
        return wall;
    }

    float seed = fract(sin(dot(cell, vec2(13.71, 27.19)) + float(buildingIndex) * 17.83) * 127.1);
    vec3 paneNormal = normalize(faceNormal +
        tangent * (0.22 * pane.x + 0.027 * sin(pane.y * 9.0 + seed * 6.28)) +
        vec3(0, 0.18 * pane.y + 0.024 * sin(pane.x * 10.0 + seed * 3.14), 0));
    vec3 incoming = normalize(worldPoint - eye);
    vec3 ray = reflect(incoming, paneNormal);
    vec3 reflection = reflectedCity(worldPoint + faceNormal * 0.04, ray);
    float fresnel = pow(1.0 - clamp(dot(-incoming, paneNormal), 0.0, 1.0), 3.0);
    vec3 tint = seed > 0.92 ? vec3(0.50, 0.37, 0.23) : vec3(0.13, 0.23, 0.34);
    vec3 glass = mix(tint, reflection, 0.60 + fresnel * 0.34);
    float rim = 1.0 - smoothstep(0.008, 0.040, min(edge.x, edge.y));
    return mix(wall, mix(glass, vec3(0.14, 0.21, 0.28), rim * 0.58), windowMask);
}

void main() {
    vec3 surface = color * light;
    if (buildingIndex >= 0 && abs(faceNormal.y) < 0.5) {
        surface = facade(surface);
    }
    float haze = smoothstep(18.0, 115.0, distanceFromEye);
    pixel = vec4(mix(surface, fog, haze), 1.0);
}
)glsl";

struct Vertex {
    float x, y, z, light;
    Vec3 normal;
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
    constexpr Vec3 normals[] = {{0, 0, -1}, {0, 0, 1}, {-1, 0, 0},
                                {1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    std::array<Vertex, 36> vertices{};
    std::size_t next = 0;
    for (std::size_t face = 0; face < std::size(faces); ++face) {
        for (int index : {0, 1, 2, 0, 2, 3}) {
            const Vec3 point = corners[faces[face][index]];
            vertices[next++] = {point.x, point.y, point.z, light[face], normals[face]};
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
    {{-12, -8, 22}, {12, 23, 12}, {0.47f, 0.54f, 0.64f}},
    {{9, -7, 25}, {13, 25, 12}, {0.38f, 0.49f, 0.62f}},
    {{0, -11.0f, 0}, {roofHalfWidth * 2 - 0.5f, 21, roofHalfDepth * 2 - 0.5f},
     {0.24f, 0.34f, 0.43f}}
};

} // namespace

struct Renderer::Graphics {
    Gl gl;
    GLuint program = 0, vao = 0, vbo = 0;
    GLint projection = -1, view = -1, center = -1, extent = -1, color = -1, orientation = -1;
    GLint eye = -1, buildingIndex = -1;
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
        orientation = gl.glGetUniformLocation(program, "orientation");
        eye = gl.glGetUniformLocation(program, "eye");
        buildingIndex = gl.glGetUniformLocation(program, "buildingIndex");
        uploadCity();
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
        gl.glEnableVertexAttribArray(2);
        gl.glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                 reinterpret_cast<const void*>(offsetof(Vertex, normal)));
        gl.glClearColor(sky.x, sky.y, sky.z, 1.0f);
        gl.glEnable(GL_DEPTH_TEST);
    }

    ~Graphics() {
        gl.glDeleteBuffers(1, &vbo);
        gl.glDeleteVertexArrays(1, &vao);
        gl.glDeleteProgram(program);
    }

    void box(const Box& box, const Basis& basis = {}, int facade = -1) const {
        gl.glUniform3f(center, box.center.x, box.center.y, box.center.z);
        gl.glUniform3f(extent, box.extent.x, box.extent.y, box.extent.z);
        gl.glUniform3f(color, box.color.x, box.color.y, box.color.z);
        const float matrix[] = {basis.x.x, basis.x.y, basis.x.z, basis.y.x, basis.y.y, basis.y.z,
                                basis.z.x, basis.z.y, basis.z.z};
        gl.glUniformMatrix3fv(orientation, 1, GL_FALSE, matrix);
        gl.glUniform1i(buildingIndex, facade);
        gl.glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    void uploadCity() const {
        constexpr std::size_t count = std::size(skyline);
        static_assert(count <= 16);
        std::array<float, count * 3> minimum{}, maximum{}, colors{};
        for (std::size_t i = 0; i < count; ++i) {
            const Box& building = skyline[i];
            const Vec3 low = building.center - building.extent * 0.5f;
            const Vec3 high = building.center + building.extent * 0.5f;
            const Vec3 tint = building.color;
            const std::size_t first = i * 3;
            const std::array lowComponents{low.x, low.y, low.z};
            const std::array highComponents{high.x, high.y, high.z};
            const std::array tintComponents{tint.x, tint.y, tint.z};
            std::copy(lowComponents.begin(), lowComponents.end(), minimum.data() + first);
            std::copy(highComponents.begin(), highComponents.end(), maximum.data() + first);
            std::copy(tintComponents.begin(), tintComponents.end(), colors.data() + first);
        }
        gl.glUniform1i(gl.glGetUniformLocation(program, "buildingCount"), static_cast<GLint>(count));
        gl.glUniform3fv(gl.glGetUniformLocation(program, "buildingMin[0]"), count, minimum.data());
        gl.glUniform3fv(gl.glGetUniformLocation(program, "buildingMax[0]"), count, maximum.data());
        gl.glUniform3fv(gl.glGetUniformLocation(program, "buildingColor[0]"), count, colors.data());
    }

    void drawSkyline() const {
        box({{0, -28, -12}, {155, 1, 140}, {0.32f, 0.37f, 0.43f}});
        for (std::size_t i = 0; i + 1 < std::size(skyline); ++i) {
            const Box& building = skyline[i];
            box(building, {}, static_cast<int>(i));
            const Vec3 top = building.center + Vec3{0, building.extent.y * 0.5f, 0};
            box({top + Vec3{0, 0.14f, 0}, {building.extent.x + 0.3f, 0.28f, building.extent.z + 0.3f},
                 {0.61f, 0.67f, 0.72f}});
        }
    }

    void drawRoof() const {
        box(skyline[std::size(skyline) - 1], {}, static_cast<int>(std::size(skyline)) - 1);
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
            box({{at.x, 0.023f, at.z}, {0.9f, 0.01f, 0.66f}, {0.21f, 0.29f, 0.35f}},
                yawRotation(-game.facing));
        }
        for (const AvatarPart& part : avatarPose(game)) {
            box({part.center, part.extent, part.color}, part.orientation);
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
    const Vec3 eye = camera.eye(game);
    const auto matrix = viewFrom(eye, camera.target(game));
    g.gl.glUniform3f(g.eye, eye.x, eye.y, eye.z);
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
