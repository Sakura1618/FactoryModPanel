#pragma once
#include "Panel.h"

class UFactoryPanelWidget;

namespace Fmp::Runtime {
Panel& Model();
void Close();
void OnConstructed(UFactoryPanelWidget* widget);
void OnDestructed(UFactoryPanelWidget* widget);
}
