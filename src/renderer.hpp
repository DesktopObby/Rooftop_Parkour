#pragma once

#include "game.hpp"

#include <memory>

class Renderer {
public:
    Renderer();
    ~Renderer();

    bool resize(int width, int height);
    void draw(const Game& game, const Camera& camera);
    void capture(const char* path) const;

private:
    struct Graphics;
    std::unique_ptr<Graphics> graphics_;
};
