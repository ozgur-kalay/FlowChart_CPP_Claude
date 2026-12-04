#include "document/command.hpp"

#include "document/workspace.hpp"

// ---------------- Node edits ----------------

CreateNodeCommand::CreateNodeCommand(std::string chartUid, Node node, int index)
    : ChartCommand(std::move(chartUid)), m_node(node), m_index(index)
{
}

bool CreateNodeCommand::Apply(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc || doc->FindNodeIndex(m_node.id) >= 0)
        return false;
    doc->InsertNode(m_index, m_node);
    doc->SetSelection({ m_node.id });
    return true;
}

bool CreateNodeCommand::Revert(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    return doc && doc->RemoveNode(m_node.id).has_value();
}

DeleteNodesCommand::DeleteNodesCommand(std::string chartUid, std::vector<Entry> entries)
    : ChartCommand(std::move(chartUid)), m_entries(std::move(entries))
{
}

bool DeleteNodesCommand::Apply(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    for (const Entry& e : m_entries)
        doc->RemoveNode(e.node.id);
    return true;
}

bool DeleteNodesCommand::Revert(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    std::vector<int> ids;
    for (const Entry& e : m_entries) // ascending index: each lands back in its old place
    {
        doc->InsertNode(e.index, e.node);
        ids.push_back(e.node.id);
    }
    doc->SetSelection(ids);
    return true;
}

SetRectsCommand::SetRectsCommand(std::string chartUid, std::vector<Entry> entries)
    : ChartCommand(std::move(chartUid)), m_entries(std::move(entries))
{
}

bool SetRectsCommand::Apply(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    for (const Entry& e : m_entries)
        doc->SetNodeRect(e.id, e.after);
    return true;
}

bool SetRectsCommand::Revert(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    for (const Entry& e : m_entries)
        doc->SetNodeRect(e.id, e.before);
    return true;
}

ReplaceNodesCommand::ReplaceNodesCommand(std::string chartUid, std::vector<Entry> entries)
    : ChartCommand(std::move(chartUid)), m_entries(std::move(entries))
{
}

bool ReplaceNodesCommand::Apply(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    for (const Entry& e : m_entries)
        doc->ReplaceNode(e.after);
    return true;
}

bool ReplaceNodesCommand::Revert(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    for (const Entry& e : m_entries)
        doc->ReplaceNode(e.before);
    return true;
}

SnapshotCommand::SnapshotCommand(std::string chartUid, ChartObjects before, ChartObjects after)
    : ChartCommand(std::move(chartUid)), m_before(std::move(before)), m_after(std::move(after))
{
}

bool SnapshotCommand::Apply(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    doc->Restore(m_after);
    return true;
}

bool SnapshotCommand::Revert(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    doc->Restore(m_before);
    return true;
}

SetLockedCommand::SetLockedCommand(std::string chartUid, std::vector<Entry> entries)
    : ChartCommand(std::move(chartUid)), m_entries(std::move(entries))
{
}

bool SetLockedCommand::Apply(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    for (const Entry& e : m_entries)
        doc->SetNodeLocked(e.id, e.after);
    return true;
}

bool SetLockedCommand::Revert(Workspace& ws)
{
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return false;
    for (const Entry& e : m_entries)
        doc->SetNodeLocked(e.id, e.before);
    return true;
}

// ---------------- Tab / chart actions ----------------

BinMoveCommand::BinMoveCommand(std::string chartUid, bool toBinOnApply)
    : m_chartUid(std::move(chartUid)), m_toBinOnApply(toBinOnApply)
{
}

bool BinMoveCommand::ToBin(Workspace& ws)
{
    return ws.RawMoveChartToBin(m_chartUid).empty();
}

bool BinMoveCommand::FromBin(Workspace& ws)
{
    return ws.RawRestoreChart(m_chartUid, /*activate*/ true).empty();
}

bool BinMoveCommand::Apply(Workspace& ws)
{
    return m_toBinOnApply ? ToBin(ws) : FromBin(ws);
}

bool BinMoveCommand::Revert(Workspace& ws)
{
    return m_toBinOnApply ? FromBin(ws) : ToBin(ws);
}

TabOpenCommand::TabOpenCommand(std::string chartUid, bool closeOnApply)
    : m_chartUid(std::move(chartUid)), m_closeOnApply(closeOnApply)
{
}

bool TabOpenCommand::Apply(Workspace& ws)
{
    return m_closeOnApply ? ws.RawCloseChart(m_chartUid) : ws.RawOpenChart(m_chartUid, true).empty();
}

bool TabOpenCommand::Revert(Workspace& ws)
{
    return m_closeOnApply ? ws.RawOpenChart(m_chartUid, true).empty() : ws.RawCloseChart(m_chartUid);
}

RenameChartCommand::RenameChartCommand(std::string chartUid, std::string before, std::string after)
    : m_chartUid(std::move(chartUid)), m_before(std::move(before)), m_after(std::move(after))
{
}

bool RenameChartCommand::Apply(Workspace& ws)
{
    return ws.RawRenameChart(m_chartUid, m_after).empty();
}

bool RenameChartCommand::Revert(Workspace& ws)
{
    return ws.RawRenameChart(m_chartUid, m_before).empty();
}

CompositeCommand::CompositeCommand(std::vector<std::unique_ptr<Command>> parts)
    : m_parts(std::move(parts))
{
}

bool CompositeCommand::Apply(Workspace& ws)
{
    bool any = false;
    for (auto& part : m_parts)
        any = part->Apply(ws) || any;
    return any;
}

bool CompositeCommand::Revert(Workspace& ws)
{
    bool any = false;
    for (auto it = m_parts.rbegin(); it != m_parts.rend(); ++it)
        any = (*it)->Revert(ws) || any;
    return any;
}
