#pragma once
#include "monitor_data.h"
#include "il2cpp.h"
#include <vector>

void InitMonitorReader();
void UpdateMonitorData();
void InvalidateMonitorCensus();
void InvalidateMapPois();
void GetActivePeasants(std::vector<void*>& outPeasants);
MonitorSnapshot GetMonitorSnapshotCopy();
void TeleportMonarchTo(float targetX);
Vector3 GetObjPos(void* comp);
