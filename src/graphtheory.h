#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// The Graphs mode: algorithms on a graph of nodes and weighted edges, each
// run recorded step by step so the interface can play it back.
//
// A graph is a node count and a list of edges {a, b, w} between node
// indices; nodes are named A, B, C… Z, then A1, B1… An edge is one-way
// from a to b when the graph is directed.
class GraphLab : public QObject {
    Q_OBJECT

public:
    explicit GraphLab(QObject *parent = nullptr);

    // [{id, name, needsStart, needsTarget, needsWeights, directedOnly,
    // undirectedOnly, about}] in display order.
    Q_INVOKABLE QVariantList algorithms() const;

    // Runs one algorithm. Returns {ok, error, steps, summary, path, edges,
    // total}. Each step is {text, current, visited, frontier, tree,
    // rejected, path, labels, colors}: node and edge indices to light up,
    // labels a text per node (a distance, an order), colors a group per
    // node (components, colouring), all for the state after that step.
    Q_INVOKABLE QVariantMap run(const QString &algorithm, int nodes, const QVariantList &edges,
                                bool directed, int start = 0, int target = -1) const;

    // A, B, … Z, A1, B1, …
    Q_INVOKABLE static QString nodeName(int index);
};
