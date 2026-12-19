/*
 * analysis.h - Plan çıktısına eklenen harita/operasyon analizleri:
 * Convex Hull, Closest Pair, Majority, Min-Max, Quickselect, K-way Merge, BFS/DFS,
 * A* vs Dijkstra, Bellman-Ford (enerji), Kruskal/Prim, Max-Flow, Set Cover,
 * Graph Coloring, Binary Search on Answer ve rota benzerliği (LCS, Edit Distance, Inversions).
 */
#ifndef ANALYSIS_H
#define ANALYSIS_H

#include "app.h"

void analysis_emit_plan(Json *j, const PlanCtx *c);
void analysis_emit_similarity(Json *j, const PlanCtx *c, const char **names, Route *routes, int n);

#endif
