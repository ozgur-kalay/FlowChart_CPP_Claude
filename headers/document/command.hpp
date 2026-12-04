#pragma once

#include "document/document.hpp"
#include "document/node.hpp"

#include <memory>
#include <string>
#include <vector>

class Workspace;

// One undoable action. Apply = do/redo, Revert = undo.
// Return false if the action can no longer be applied/reverted (e.g. its chart was permanently deleted);
// the history then drops it.
class Command
{
public:
    virtual ~Command() = default;
    virtual bool Apply(Workspace& ws) = 0;
    virtual bool Revert(Workspace& ws) = 0;

    // Uid of the chart this edits ("" for project-level actions like closing a tab).
    // Before undo/redo the workspace opens + activates that chart.
    virtual std::string ChartUid() const { return {}; }
};

// ------------------------------------------------------------------------------------------------
// Node edits (inside one chart)
// ------------------------------------------------------------------------------------------------

class ChartCommand : public Command
{
public:
    explicit ChartCommand(std::string chartUid) : m_chartUid(std::move(chartUid)) {}
    std::string ChartUid() const override { return m_chartUid; }

protected:
    std::string m_chartUid;
};

// Create one node at an index.
class CreateNodeCommand : public ChartCommand
{
public:
    CreateNodeCommand(std::string chartUid, Node node, int index);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    Node m_node;
    int m_index;
};

// Delete several nodes (remembers their positions in the draw order).
class DeleteNodesCommand : public ChartCommand
{
public:
    struct Entry
    {
        int index; // draw-order index before deletion
        Node node;
    };
    DeleteNodesCommand(std::string chartUid, std::vector<Entry> entries); // entries sorted by index
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    std::vector<Entry> m_entries;
};

// Move and/or resize nodes (one drag or one resize = one command).
class SetRectsCommand : public ChartCommand
{
public:
    struct Entry
    {
        int id;
        Recti before;
        Recti after;
    };
    SetRectsCommand(std::string chartUid, std::vector<Entry> entries);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    std::vector<Entry> m_entries;
};

// Replace whole nodes (text edits, divider drags: text + size + title height change together).
class ReplaceNodesCommand : public ChartCommand
{
public:
    struct Entry
    {
        Node before;
        Node after;
    };
    ReplaceNodesCommand(std::string chartUid, std::vector<Entry> entries);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    std::vector<Entry> m_entries;
};

// Whole-chart before/after (nodes + connectors). Used where several objects change by rules
// (connector create/edit, delete with connector rules). Charts are small, so this is cheap.
class SnapshotCommand : public ChartCommand
{
public:
    SnapshotCommand(std::string chartUid, ChartObjects before, ChartObjects after);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    ChartObjects m_before;
    ChartObjects m_after;
};

// Lock / unlock nodes.
class SetLockedCommand : public ChartCommand
{
public:
    struct Entry
    {
        int id;
        bool before;
        bool after;
    };
    SetLockedCommand(std::string chartUid, std::vector<Entry> entries);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    std::vector<Entry> m_entries;
};

// ------------------------------------------------------------------------------------------------
// Tab / chart actions (project level). Charts are found by uid, so renames on restore are safe.
// ------------------------------------------------------------------------------------------------

// Opposite pair: a chart goes to the Bin (Apply) / comes back from the Bin (Revert), or the reverse.
class BinMoveCommand : public Command
{
public:
    // toBinOnApply = true : Apply moves the chart to the Bin, Revert restores it  (Delete chart)
    // toBinOnApply = false: Apply restores it, Revert moves it to the Bin        (New chart, Restore from Bin)
    BinMoveCommand(std::string chartUid, bool toBinOnApply);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    bool ToBin(Workspace& ws);
    bool FromBin(Workspace& ws);

    std::string m_chartUid;
    bool m_toBinOnApply;
};

// Opposite pair: a tab closes (Apply) / reopens (Revert), or the reverse.
class TabOpenCommand : public Command
{
public:
    // closeOnApply = true : Close tab;   closeOnApply = false: Reopen a closed chart.
    TabOpenCommand(std::string chartUid, bool closeOnApply);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    std::string m_chartUid;
    bool m_closeOnApply;
};

// Rename a chart (file, tab, project chart list). Found by uid, so it works open or closed.
class RenameChartCommand : public Command
{
public:
    RenameChartCommand(std::string chartUid, std::string before, std::string after);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;

private:
    std::string m_chartUid;
    std::string m_before;
    std::string m_after;
};

// Several commands as one undo step (e.g. restoring several charts from the Bin at once).
class CompositeCommand : public Command
{
public:
    explicit CompositeCommand(std::vector<std::unique_ptr<Command>> parts);
    bool Apply(Workspace& ws) override;
    bool Revert(Workspace& ws) override;
    std::string ChartUid() const override { return m_parts.empty() ? std::string{} : m_parts.front()->ChartUid(); }

private:
    std::vector<std::unique_ptr<Command>> m_parts;
};
