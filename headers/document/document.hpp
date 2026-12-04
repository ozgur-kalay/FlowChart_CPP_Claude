#pragma once

#include "canvas/canvas_camera.hpp"
#include "document/connector.hpp"
#include "document/node.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// All objects of a chart (used for whole-chart undo snapshots).
struct ChartObjects
{
    std::vector<Node> nodes;
    std::vector<Connector> connectors;
};

// One chart open in a tab: its data, camera, selection and file.
class Document
{
public:
    // Creates an empty chart in memory (not saved yet) with a new unique id.
    Document(std::string name, std::filesystem::path filePath);

    // Loads a chart file. Returns false (and sets error) if it cannot be read.
    // A chart without a "uid" gets one (and is saved).
    bool Load(std::string& error);

    // Writes the chart file (autosave). Returns false on failure.
    bool Save();

    // Reads only the uid of a chart file ("" if none / unreadable). Used to find charts by id.
    static std::string ReadUid(const std::filesystem::path& filePath);
    // Gives a chart FILE a brand-new uid (used when a copied file duplicates another chart's uid).
    static bool AssignNewUid(const std::filesystem::path& filePath);
    static std::string GenerateUid();

    const std::string& Name() const { return m_name; }
    const std::string& Uid() const { return m_uid; }
    const std::filesystem::path& FilePath() const { return m_filePath; }
    // After the chart FILE was renamed (Workspace::RawRenameChart). Next save writes the new name.
    void SetNameAndPath(std::string name, std::filesystem::path filePath)
    {
        m_name = std::move(name);
        m_filePath = std::move(filePath);
    }

    CanvasCamera& Camera() { return m_camera; }
    const CanvasCamera& Camera() const { return m_camera; }

    bool LastSaveFailed() const { return m_lastSaveFailed; }

    // --- Nodes (draw order = vector order) ---
    const std::vector<Node>& Nodes() const { return m_nodes; }
    int  FindNodeIndex(int id) const;          // -1 if not found
    Node* FindNode(int id);
    const Node* FindNode(int id) const;
    int  TakeNextId() { return m_nextId++; }
    void InsertNode(int index, const Node& node); // index clamped
    std::optional<Node> RemoveNode(int id);
    bool SetNodeRect(int id, const Recti& rect);
    bool SetNodeLocked(int id, bool locked);
    bool ReplaceNode(const Node& node); // same id: replaces everything (text, rect, title height...)

    // --- Connectors (drawn over all nodes, in list order) ---
    const std::vector<Connector>& Connectors() const { return m_connectors; }
    const Connector* FindConnector(int id) const;
    void AddConnector(const Connector& c);
    bool ReplaceConnector(const Connector& c);
    bool RemoveConnector(int id);

    // Whole-chart snapshot (undo for multi-object edits such as delete with connector rules).
    ChartObjects Snapshot() const { return { m_nodes, m_connectors }; }
    void Restore(const ChartObjects& objects);

    // --- Connector selection (runtime) ---
    const std::vector<int>& SelectedConnectors() const { return m_connectorSelection; }
    bool IsConnectorSelected(int id) const;
    void SelectConnector(int id);
    void DeselectConnector(int id);
    void SetConnectorSelection(std::vector<int> ids);

    // --- Selection (runtime only, not saved) ---
    const std::vector<int>& Selection() const { return m_selection; }
    bool IsSelected(int id) const;
    void ClearSelection() { m_selection.clear(); m_connectorSelection.clear(); }
    void Select(int id);
    void Deselect(int id);
    void SetSelection(std::vector<int> ids);
    void PruneSelection(); // drops ids that no longer exist

private:

    std::string m_name;
    std::string m_uid;
    std::filesystem::path m_filePath;
    CanvasCamera m_camera;
    bool m_lastSaveFailed = false;

    std::vector<Node> m_nodes;
    std::vector<Connector> m_connectors;
    int m_nextId = 1;
    std::vector<int> m_selection;
    std::vector<int> m_connectorSelection;
};
