#include "scenes/scene_manager.hpp"

#include "scenes/editor_scene.hpp"
#include "scenes/start_scene.hpp"

SceneManager& SceneManager::GetInstance()
{
    static SceneManager instance;
    return instance;
}

void SceneManager::RequestScene(SceneId id)
{
    m_pending = id;
}

void SceneManager::ApplyPendingScene()
{
    if (!m_pending)
        return;

    m_current = CreateScene(*m_pending);
    m_pending.reset();
}

void SceneManager::Update()
{
    if (m_current)
        m_current->Update();
}

void SceneManager::Draw()
{
    if (m_current)
        m_current->Draw();
}

std::unique_ptr<Scene> SceneManager::CreateScene(SceneId id)
{
    switch (id)
    {
    case SceneId::Start:  return std::make_unique<StartScene>();
    case SceneId::Editor: return std::make_unique<EditorScene>();
    }
    return nullptr;
}
