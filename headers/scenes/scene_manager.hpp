#pragma once

#include "scenes/scene.hpp"

#include <memory>
#include <optional>

enum class SceneId
{
    Start,
    Editor,
};

// Singleton that owns the active scene.
// Scene changes are requested during a frame and applied at the end of it,
// so a scene is never destroyed while it is running.
class SceneManager
{
public:
    static SceneManager& GetInstance();

    SceneManager(const SceneManager&) = delete;
    SceneManager& operator=(const SceneManager&) = delete;

    void RequestScene(SceneId id);
    void ApplyPendingScene(); // call once per frame, after drawing

    void Update();
    void Draw();

private:
    SceneManager() = default;

    static std::unique_ptr<Scene> CreateScene(SceneId id);

    std::unique_ptr<Scene> m_current;
    std::optional<SceneId> m_pending;
};
