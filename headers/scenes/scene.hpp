#pragma once

// Base class for a full-window screen (Start screen, Editor, ...).
class Scene
{
public:
    virtual ~Scene() = default;

    virtual void Update() = 0; // input + logic, once per frame
    virtual void Draw() = 0;   // called between BeginDrawing/EndDrawing
};
