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
void TeleportMonarchTo(float targetX, const char* label = nullptr);
void TeleportToCampfire();
void TeleportToLeftWall();
void TeleportToRightWall();
void TeleportToNextFarmland();
Vector3 GetObjPos(void* comp);
