#include "graphtheory.h"

#include "sciences.h"

#include <QCoreApplication>
#include <algorithm>
#include <cmath>
#include <deque>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <vector>

#define N(text) QT_TRANSLATE_NOOP("GraphLab", text)

namespace {
constexpr double infinity = std::numeric_limits<double>::infinity();


struct Edge {
    int a, b;
    double w;
};

struct Arc {
    int to;
    double w;
    int edge;
};

QString number(double value) {
    if (std::isinf(value))
        return value > 0 ? QStringLiteral("∞") : QStringLiteral("−∞");
    return Sciences::formatScience(value);
}

// The state a step shows, built up as an algorithm runs and copied into a
// step whenever something worth seeing happens.
class Recorder {
public:
    explicit Recorder(int nodes) : visited(nodes, false), labels(nodes), colors(nodes, -1) {}

    std::vector<bool> visited;
    std::vector<int> frontier;
    std::vector<int> tree;
    std::vector<int> rejected;
    std::vector<int> path;
    std::vector<QString> labels;
    std::vector<int> colors;
    int current = -1;
    QVariantList steps;

    void record(const QString &text) {
        QVariantList visitedList, frontierList, treeList, rejectedList, pathList, labelList, colorList;
        for (int i = 0; i < int(visited.size()); ++i) {
            if (visited[i])
                visitedList << i;
        }
        for (int v : frontier)
            frontierList << v;
        for (int e : tree)
            treeList << e;
        for (int e : rejected)
            rejectedList << e;
        for (int v : path)
            pathList << v;
        for (const QString &label : labels)
            labelList << label;
        for (int c : colors)
            colorList << c;
        steps << QVariantMap{{"text", text}, {"current", current}, {"visited", visitedList},
                             {"frontier", frontierList}, {"tree", treeList}, {"rejected", rejectedList},
                             {"path", pathList}, {"labels", labelList}, {"colors", colorList}};
    }
};

QString names(const std::vector<int> &nodes) {
    QStringList list;
    for (int v : nodes)
        list << GraphLab::nodeName(v);
    return list.join(QStringLiteral(", "));
}

// Walks parent links back from the target, or empty when it can't be reached.
std::vector<int> pathTo(int target, const std::vector<int> &parent, const std::vector<int> &parentEdge,
                        std::vector<int> *edges) {
    std::vector<int> nodes;
    for (int v = target; v >= 0; v = parent[v]) {
        nodes.push_back(v);
        if (parentEdge[v] >= 0)
            edges->push_back(parentEdge[v]);
        if (nodes.size() > parent.size())
            return {};
    }
    std::reverse(nodes.begin(), nodes.end());
    return nodes;
}
}

GraphLab::GraphLab(QObject *parent) : QObject(parent) {}

QString GraphLab::nodeName(int index) {
    if (index < 0)
        return QStringLiteral("?");
    const QChar letter(QLatin1Char('A' + index % 26));
    return index < 26 ? QString(letter) : QString(letter) + QString::number(index / 26);
}

QVariantList GraphLab::algorithms() const {
    struct Info {
        const char *id, *name, *about;
        bool start, target, weights, directedOnly, undirectedOnly;
    };
    static const Info list[] = {
        {"bfs", N("Breadth-first search (BFS)"),
         N("Visits the nodes in rings around the start: first its neighbours, then theirs. In an unweighted graph it finds the paths with the fewest edges."),
         true, true, false, false, false},
        {"dfs", N("Depth-first search (DFS)"),
         N("Goes as deep as it can along one branch before backing up to try the next."),
         true, false, false, false, false},
        {"dijkstra", N("Shortest path (Dijkstra)"),
         N("Always settles the closest node not yet settled, so each distance it fixes is final. Weights must not be negative."),
         true, true, true, false, false},
        {"bellman", N("Shortest path (Bellman–Ford)"),
         N("Relaxes every edge again and again; slower than Dijkstra, but it handles negative weights and finds negative cycles."),
         true, true, true, false, false},
        {"prim", N("Minimum spanning tree (Prim)"),
         N("Grows one tree from the start, always adding the cheapest edge that reaches a new node."),
         true, false, true, false, true},
        {"kruskal", N("Minimum spanning tree (Kruskal)"),
         N("Takes the edges from cheapest up, skipping any that would close a cycle."),
         false, false, true, false, true},
        {"topological", N("Topological sort (Kahn)"),
         N("Orders the nodes so every edge points forward, as tasks that must wait for others. Only possible without cycles."),
         false, false, false, true, false},
        {"components", N("Connected components"),
         N("Groups the nodes that can reach each other. In a directed graph, the strongly connected ones (Kosaraju)."),
         false, false, false, false, false},
        {"coloring", N("Graph colouring (Welsh–Powell)"),
         N("Gives neighbours different colours, colouring the busiest nodes first. Greedy: often, not always, the fewest colours."),
         false, false, false, false, true},
        {"cycle", N("Find a cycle"),
         N("Looks for a closed path with depth-first search."),
         false, false, false, false, false},
    };
    QVariantList result;
    for (const Info &info : list) {
        result << QVariantMap{{"id", info.id}, {"name", tr(info.name)}, {"about", tr(info.about)},
                              {"needsStart", info.start}, {"needsTarget", info.target},
                              {"needsWeights", info.weights}, {"directedOnly", info.directedOnly},
                              {"undirectedOnly", info.undirectedOnly}};
    }
    return result;
}

QVariantMap GraphLab::run(const QString &algorithm, int n, const QVariantList &edgeList, bool directed,
                          int start, int target) const {
    QVariantMap result{{"ok", false}};
    if (n <= 0) {
        result.insert(QStringLiteral("error"), tr(N("Add some nodes first")));
        return result;
    }
    std::vector<Edge> edges;
    // An edge naming a node that doesn't exist keeps its place in the
    // list, so the indices still match the caller's, but is left out.
    std::vector<bool> valid;
    for (const QVariant &item : edgeList) {
        const QVariantMap map = item.toMap();
        const int a = map.value(QStringLiteral("a")).toInt(), b = map.value(QStringLiteral("b")).toInt();
        bool ok = false;
        double w = map.value(QStringLiteral("w")).toDouble(&ok);
        if (!ok || !std::isfinite(w))
            w = 1;
        const bool inside = a >= 0 && a < n && b >= 0 && b < n;
        edges.push_back(inside ? Edge{a, b, w} : Edge{0, 0, 0});
        valid.push_back(inside);
    }
    std::vector<std::vector<Arc>> out(n), in(n);
    for (int e = 0; e < int(edges.size()); ++e) {
        const Edge &edge = edges[e];
        if (!valid[e])
            continue;
        out[edge.a].push_back({edge.b, edge.w, e});
        in[edge.b].push_back({edge.a, edge.w, e});
        if (!directed && edge.a != edge.b)
            out[edge.b].push_back({edge.a, edge.w, e});
    }
    // Neighbours in name order, so every run reads the same way.
    for (auto &arcs : out)
        std::stable_sort(arcs.begin(), arcs.end(), [](const Arc &x, const Arc &y) { return x.to < y.to; });
    start = std::clamp(start, 0, n - 1);
    if (target >= n)
        target = -1;

    Recorder r(n);
    QString summary;
    std::vector<int> resultPath, resultEdges;
    double total = 0;

    if (algorithm == QLatin1String("bfs")) {
        std::vector<int> parent(n, -1), parentEdge(n, -1), level(n, -1), order;
        std::deque<int> queue{start};
        r.visited[start] = true;
        level[start] = 0;
        r.labels[start] = QStringLiteral("0");
        r.frontier = {start};
        r.record(tr(N("Start at %1: put it in the queue")).arg(nodeName(start)));
        while (!queue.empty()) {
            const int u = queue.front();
            queue.pop_front();
            r.current = u;
            order.push_back(u);
            std::vector<int> added;
            for (const Arc &arc : out[u]) {
                if (r.visited[arc.to])
                    continue;
                r.visited[arc.to] = true;
                parent[arc.to] = u;
                parentEdge[arc.to] = arc.edge;
                level[arc.to] = level[u] + 1;
                r.labels[arc.to] = QString::number(level[arc.to]);
                r.tree.push_back(arc.edge);
                queue.push_back(arc.to);
                added.push_back(arc.to);
            }
            r.frontier.assign(queue.begin(), queue.end());
            r.record(added.empty() ? tr(N("Take %1 from the queue: no new neighbours")).arg(nodeName(u))
                                   : tr(N("Take %1 from the queue; add %2")).arg(nodeName(u), names(added)));
        }
        r.current = -1;
        summary = tr(N("Order: %1")).arg(names(order));
        if (target >= 0) {
            if (level[target] < 0) {
                summary += QStringLiteral("\n") + tr(N("%1 can't be reached from %2")).arg(nodeName(target), nodeName(start));
            } else {
                resultPath = pathTo(target, parent, parentEdge, &resultEdges);
                summary += QStringLiteral("\n") + tr(N("Fewest edges from %1 to %2: %3 (%4)"))
                    .arg(nodeName(start), nodeName(target), QString::number(level[target]), names(resultPath));
            }
        }
    } else if (algorithm == QLatin1String("dfs")) {
        std::vector<int> order;
        std::function<void(int)> visit = [&](int u) {
            r.visited[u] = true;
            order.push_back(u);
            r.labels[u] = QString::number(order.size());
            r.current = u;
            r.frontier.push_back(u);
            r.record(tr(N("Visit %1 (number %2)")).arg(nodeName(u)).arg(order.size()));
            for (const Arc &arc : out[u]) {
                if (r.visited[arc.to])
                    continue;
                r.tree.push_back(arc.edge);
                visit(arc.to);
                r.current = u;
                r.record(tr(N("Back at %1")).arg(nodeName(u)));
            }
            r.frontier.pop_back();
        };
        visit(start);
        r.current = -1;
        r.record(tr(N("Nothing left to explore from %1")).arg(nodeName(start)));
        summary = tr(N("Order: %1")).arg(names(order));
    } else if (algorithm == QLatin1String("dijkstra")) {
        for (int e = 0; e < int(edges.size()); ++e) {
            if (valid[e] && edges[e].w < 0) {
                result.insert(QStringLiteral("error"), tr(N("Dijkstra needs weights that aren't negative: try Bellman–Ford")));
                return result;
            }
        }
        std::vector<double> distance(n, infinity);
        std::vector<int> parent(n, -1), parentEdge(n, -1);
        distance[start] = 0;
        for (int v = 0; v < n; ++v)
            r.labels[v] = number(distance[v]);
        using Item = std::pair<double, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
        queue.push({0, start});
        r.frontier = {start};
        r.record(tr(N("%1 is 0 from itself; every other node starts at ∞")).arg(nodeName(start)));
        while (!queue.empty()) {
            const auto [d, u] = queue.top();
            queue.pop();
            if (r.visited[u] || d > distance[u])
                continue;
            r.visited[u] = true;
            r.current = u;
            std::vector<int> improved;
            for (const Arc &arc : out[u]) {
                if (r.visited[arc.to] || distance[u] + arc.w >= distance[arc.to])
                    continue;
                distance[arc.to] = distance[u] + arc.w;
                // The tree holds each node's best edge so far.
                if (parentEdge[arc.to] >= 0)
                    r.tree.erase(std::remove(r.tree.begin(), r.tree.end(), parentEdge[arc.to]), r.tree.end());
                parent[arc.to] = u;
                parentEdge[arc.to] = arc.edge;
                r.tree.push_back(arc.edge);
                r.labels[arc.to] = number(distance[arc.to]);
                queue.push({distance[arc.to], arc.to});
                improved.push_back(arc.to);
            }
            r.frontier.clear();
            for (int v = 0; v < n; ++v) {
                if (!r.visited[v] && std::isfinite(distance[v]))
                    r.frontier.push_back(v);
            }
            QString text = tr(N("Settle %1 at distance %2")).arg(nodeName(u), number(distance[u]));
            if (!improved.empty())
                text += QStringLiteral("; ") + tr(N("shorter way to %1 through it")).arg(names(improved));
            r.record(text);
            if (u == target)
                break;
        }
        r.current = -1;
        if (target >= 0) {
            if (!std::isfinite(distance[target])) {
                summary = tr(N("%1 can't be reached from %2")).arg(nodeName(target), nodeName(start));
            } else {
                resultPath = pathTo(target, parent, parentEdge, &resultEdges);
                total = distance[target];
                summary = tr(N("Shortest path %1 → %2: %3, length %4"))
                    .arg(nodeName(start), nodeName(target), names(resultPath), number(total));
            }
        } else {
            QStringList list;
            for (int v = 0; v < n; ++v)
                list << nodeName(v) + QStringLiteral(" ") + number(distance[v]);
            summary = tr(N("Distances from %1: %2")).arg(nodeName(start), list.join(QStringLiteral(", ")));
        }
    } else if (algorithm == QLatin1String("bellman")) {
        std::vector<double> distance(n, infinity);
        std::vector<int> parent(n, -1), parentEdge(n, -1);
        distance[start] = 0;
        for (int v = 0; v < n; ++v)
            r.labels[v] = number(distance[v]);
        r.visited[start] = true;
        r.record(tr(N("%1 is 0 from itself; every other node starts at ∞")).arg(nodeName(start)));
        // Every edge in both directions when undirected.
        std::vector<std::pair<Edge, int>> arcs;
        for (int e = 0; e < int(edges.size()); ++e) {
            if (!valid[e])
                continue;
            arcs.push_back({edges[e], e});
            if (!directed)
                arcs.push_back({{edges[e].b, edges[e].a, edges[e].w}, e});
        }
        bool negativeCycle = false;
        for (int round = 1; round <= n; ++round) {
            std::vector<int> improved;
            for (const auto &[edge, index] : arcs) {
                if (std::isfinite(distance[edge.a]) && distance[edge.a] + edge.w < distance[edge.b] - 1e-12) {
                    if (round == n) {
                        negativeCycle = true;
                        r.rejected.push_back(index);
                        continue;
                    }
                    distance[edge.b] = distance[edge.a] + edge.w;
                    if (parentEdge[edge.b] >= 0)
                        r.tree.erase(std::remove(r.tree.begin(), r.tree.end(), parentEdge[edge.b]), r.tree.end());
                    parent[edge.b] = edge.a;
                    parentEdge[edge.b] = index;
                    r.tree.push_back(index);
                    r.labels[edge.b] = number(distance[edge.b]);
                    r.visited[edge.b] = true;
                    if (std::find(improved.begin(), improved.end(), edge.b) == improved.end())
                        improved.push_back(edge.b);
                }
            }
            if (round == n)
                break;
            r.frontier = improved;
            r.record(improved.empty() ? tr(N("Round %1: nothing changes, so the distances are final")).arg(round)
                                      : tr(N("Round %1: shorter ways to %2")).arg(round).arg(names(improved)));
            if (improved.empty())
                break;
        }
        r.frontier.clear();
        if (negativeCycle) {
            r.record(tr(N("An edge still shortens a path after every round: there is a negative cycle")));
            summary = tr(N("There is a negative cycle, so some paths have no shortest length"));
        } else if (target >= 0) {
            if (!std::isfinite(distance[target])) {
                summary = tr(N("%1 can't be reached from %2")).arg(nodeName(target), nodeName(start));
            } else {
                resultPath = pathTo(target, parent, parentEdge, &resultEdges);
                total = distance[target];
                summary = tr(N("Shortest path %1 → %2: %3, length %4"))
                    .arg(nodeName(start), nodeName(target), names(resultPath), number(total));
            }
        } else {
            QStringList list;
            for (int v = 0; v < n; ++v)
                list << nodeName(v) + QStringLiteral(" ") + number(distance[v]);
            summary = tr(N("Distances from %1: %2")).arg(nodeName(start), list.join(QStringLiteral(", ")));
        }
    } else if (algorithm == QLatin1String("prim")) {
        r.visited[start] = true;
        r.record(tr(N("Start the tree at %1")).arg(nodeName(start)));
        int count = 1;
        while (count < n) {
            int best = -1, bestNode = -1;
            double bestWeight = infinity;
            for (int u = 0; u < n; ++u) {
                if (!r.visited[u])
                    continue;
                for (const Arc &arc : out[u]) {
                    if (!r.visited[arc.to] && arc.w < bestWeight) {
                        bestWeight = arc.w;
                        best = arc.edge;
                        bestNode = arc.to;
                    }
                }
            }
            if (best < 0)
                break;
            r.visited[bestNode] = true;
            r.current = bestNode;
            r.tree.push_back(best);
            total += bestWeight;
            ++count;
            r.record(tr(N("Cheapest edge out of the tree: %1–%2 (%3); total %4"))
                         .arg(nodeName(edges[best].a), nodeName(edges[best].b), number(bestWeight), number(total)));
        }
        r.current = -1;
        resultEdges = r.tree;
        summary = count < n ? tr(N("The graph isn't connected: this tree spans %1 of %2 nodes, weight %3"))
                                  .arg(count).arg(n).arg(number(total))
                            : tr(N("Minimum spanning tree: %1 edges, total weight %2")).arg(n - 1).arg(number(total));
    } else if (algorithm == QLatin1String("kruskal")) {
        std::vector<int> order(edges.size());
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return edges[x].w < edges[y].w; });
        std::vector<int> root(n);
        std::iota(root.begin(), root.end(), 0);
        const std::function<int(int)> find = [&](int v) { return root[v] == v ? v : root[v] = find(root[v]); };
        r.record(tr(N("Sort the edges by weight, cheapest first")));
        int taken = 0;
        for (int e : order) {
            const Edge &edge = edges[e];
            if (!valid[e] || edge.a == edge.b)
                continue;
            const int x = find(edge.a), y = find(edge.b);
            r.current = -1;
            if (x == y) {
                r.rejected.push_back(e);
                r.record(tr(N("Skip %1–%2 (%3): it would close a cycle"))
                             .arg(nodeName(edge.a), nodeName(edge.b), number(edge.w)));
                continue;
            }
            root[x] = y;
            r.tree.push_back(e);
            r.visited[edge.a] = r.visited[edge.b] = true;
            total += edge.w;
            ++taken;
            r.record(tr(N("Take %1–%2 (%3); total %4")).arg(nodeName(edge.a), nodeName(edge.b), number(edge.w), number(total)));
            if (taken == n - 1)
                break;
        }
        resultEdges = r.tree;
        summary = taken < n - 1 ? tr(N("The graph isn't connected: a forest of %1 edges, weight %2")).arg(taken).arg(number(total))
                                : tr(N("Minimum spanning tree: %1 edges, total weight %2")).arg(n - 1).arg(number(total));
    } else if (algorithm == QLatin1String("topological")) {
        if (!directed) {
            result.insert(QStringLiteral("error"), tr(N("Topological sort needs a directed graph")));
            return result;
        }
        std::vector<int> indegree(n, 0), order;
        for (int e = 0; e < int(edges.size()); ++e) {
            if (valid[e])
                ++indegree[edges[e].b];
        }
        for (int v = 0; v < n; ++v)
            r.labels[v] = tr(N("in %1")).arg(indegree[v]);
        std::vector<int> ready;
        for (int v = 0; v < n; ++v) {
            if (indegree[v] == 0)
                ready.push_back(v);
        }
        r.frontier = ready;
        r.record(tr(N("Nodes nothing points to can go first: %1")).arg(ready.empty() ? QStringLiteral("—") : names(ready)));
        while (!ready.empty()) {
            const int u = ready.front();
            ready.erase(ready.begin());
            order.push_back(u);
            r.visited[u] = true;
            r.current = u;
            r.labels[u] = QStringLiteral("#%1").arg(order.size());
            std::vector<int> freed;
            for (const Arc &arc : out[u]) {
                r.tree.push_back(arc.edge);
                if (--indegree[arc.to] == 0) {
                    ready.push_back(arc.to);
                    freed.push_back(arc.to);
                }
                if (!r.visited[arc.to])
                    r.labels[arc.to] = tr(N("in %1")).arg(indegree[arc.to]);
            }
            std::sort(ready.begin(), ready.end());
            r.frontier = ready;
            r.record(freed.empty() ? tr(N("Place %1 as number %2")).arg(nodeName(u)).arg(order.size())
                                   : tr(N("Place %1 as number %2; now %3 can go")).arg(nodeName(u)).arg(order.size()).arg(names(freed)));
        }
        r.current = -1;
        if (int(order.size()) < n) {
            std::vector<int> stuck;
            for (int v = 0; v < n; ++v) {
                if (!r.visited[v])
                    stuck.push_back(v);
            }
            r.frontier = stuck;
            r.record(tr(N("%1 still wait on each other: there is a cycle")).arg(names(stuck)));
            summary = tr(N("No order exists: %1 form a cycle")).arg(names(stuck));
        } else {
            summary = tr(N("Order: %1")).arg(names(order));
            resultPath = order;
        }
    } else if (algorithm == QLatin1String("components")) {
        int count = 0;
        if (!directed) {
            for (int s = 0; s < n; ++s) {
                if (r.colors[s] >= 0)
                    continue;
                std::vector<int> members;
                std::deque<int> queue{s};
                r.colors[s] = count;
                while (!queue.empty()) {
                    const int u = queue.front();
                    queue.pop_front();
                    members.push_back(u);
                    r.visited[u] = true;
                    for (const Arc &arc : out[u]) {
                        if (r.colors[arc.to] < 0) {
                            r.colors[arc.to] = count;
                            r.tree.push_back(arc.edge);
                            queue.push_back(arc.to);
                        }
                    }
                }
                std::sort(members.begin(), members.end());
                ++count;
                r.record(tr(N("Component %1: %2")).arg(count).arg(names(members)));
            }
        } else {
            // Kosaraju: finish order on the graph, then search the reversed
            // graph in reverse finish order.
            std::vector<bool> seen(n, false);
            std::vector<int> finished;
            const std::function<void(int)> first = [&](int u) {
                seen[u] = true;
                for (const Arc &arc : out[u]) {
                    if (!seen[arc.to])
                        first(arc.to);
                }
                finished.push_back(u);
            };
            for (int v = 0; v < n; ++v) {
                if (!seen[v])
                    first(v);
            }
            r.record(tr(N("First pass: note the order each node is finished in")));
            for (auto it = finished.rbegin(); it != finished.rend(); ++it) {
                if (r.colors[*it] >= 0)
                    continue;
                std::vector<int> members;
                std::vector<int> stack{*it};
                r.colors[*it] = count;
                while (!stack.empty()) {
                    const int u = stack.back();
                    stack.pop_back();
                    members.push_back(u);
                    r.visited[u] = true;
                    for (const Arc &arc : in[u]) {
                        if (r.colors[arc.to] < 0) {
                            r.colors[arc.to] = count;
                            stack.push_back(arc.to);
                        }
                    }
                }
                for (int e = 0; e < int(edges.size()); ++e) {
                    if (valid[e] && r.colors[edges[e].a] == count && r.colors[edges[e].b] == count)
                        r.tree.push_back(e);
                }
                std::sort(members.begin(), members.end());
                ++count;
                r.record(tr(N("Strongly connected component %1: %2")).arg(count).arg(names(members)));
            }
        }
        summary = directed ? tr(N("%1 strongly connected components")).arg(count)
                           : tr(N("%1 connected components")).arg(count);
    } else if (algorithm == QLatin1String("coloring")) {
        std::vector<int> order(n);
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return out[x].size() > out[y].size(); });
        r.record(tr(N("Order the nodes by how many neighbours they have: %1")).arg(names(order)));
        int used = 0;
        for (int u : order) {
            std::vector<bool> taken(n + 1, false);
            for (const Arc &arc : out[u]) {
                if (r.colors[arc.to] >= 0)
                    taken[r.colors[arc.to]] = true;
            }
            int colour = 0;
            while (taken[colour])
                ++colour;
            r.colors[u] = colour;
            r.labels[u] = QString::number(colour + 1);
            r.visited[u] = true;
            r.current = u;
            used = std::max(used, colour + 1);
            r.record(tr(N("%1 gets colour %2, the first its neighbours don't have")).arg(nodeName(u)).arg(colour + 1));
        }
        r.current = -1;
        summary = tr(N("%1 colours used")).arg(used);
    } else if (algorithm == QLatin1String("cycle")) {
        // 0 unseen, 1 on the current path, 2 done.
        std::vector<int> state(n, 0), parent(n, -1), parentEdge(n, -1);
        std::vector<int> cycleNodes, cycleEdges;
        const std::function<bool(int, int)> visit = [&](int u, int viaEdge) {
            state[u] = 1;
            r.visited[u] = true;
            r.current = u;
            r.frontier.push_back(u);
            r.record(tr(N("Walk to %1")).arg(nodeName(u)));
            for (const Arc &arc : out[u]) {
                if (!directed && arc.edge == viaEdge)
                    continue;
                if (state[arc.to] == 1) {
                    // Back to a node on the current path: that is the cycle.
                    cycleEdges.push_back(arc.edge);
                    for (int v = u; v != arc.to && v >= 0; v = parent[v]) {
                        cycleNodes.push_back(v);
                        cycleEdges.push_back(parentEdge[v]);
                    }
                    cycleNodes.push_back(arc.to);
                    std::reverse(cycleNodes.begin(), cycleNodes.end());
                    return true;
                }
                if (state[arc.to] == 0) {
                    parent[arc.to] = u;
                    parentEdge[arc.to] = arc.edge;
                    r.tree.push_back(arc.edge);
                    if (visit(arc.to, arc.edge))
                        return true;
                }
            }
            state[u] = 2;
            r.frontier.pop_back();
            return false;
        };
        bool found = false;
        for (int s = 0; s < n && !found; ++s) {
            if (state[s] == 0)
                found = visit(s, -1);
        }
        r.current = -1;
        if (found) {
            r.tree = cycleEdges;
            r.path = cycleNodes;
            resultPath = cycleNodes;
            resultEdges = cycleEdges;
            std::vector<int> loop = cycleNodes;
            loop.push_back(cycleNodes.front());
            r.record(tr(N("Back to a node already on the path: a cycle")));
            summary = tr(N("Cycle: %1")).arg(names(loop).replace(QStringLiteral(", "), QStringLiteral(" → ")));
        } else {
            r.record(tr(N("Every path ends without coming back")));
            summary = directed ? tr(N("No cycle: the graph is acyclic")) : tr(N("No cycle: the graph is a forest"));
        }
    } else {
        result.insert(QStringLiteral("error"), tr(N("Unknown algorithm")));
        return result;
    }

    // The final step shows the answer: the path or tree it found.
    if (!resultPath.empty() || !resultEdges.empty()) {
        r.path = resultPath;
        r.tree = resultEdges;
        r.frontier.clear();
        r.current = -1;
        r.record(summary);
    }
    QVariantList path, answerEdges;
    for (int v : resultPath)
        path << v;
    for (int e : resultEdges)
        answerEdges << e;
    result.insert(QStringLiteral("steps"), r.steps);
    result.insert(QStringLiteral("summary"), summary);
    result.insert(QStringLiteral("path"), path);
    result.insert(QStringLiteral("edges"), answerEdges);
    result.insert(QStringLiteral("total"), total);
    result.insert(QStringLiteral("ok"), true);
    return result;
}
