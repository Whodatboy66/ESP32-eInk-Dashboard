#pragma once
// The personal widgets (stage 4, docs/plans/STAGE4_PERSONAL_WIDGETS.md): tasks, the note,
// birthdays. Data from src/personal/UserStore.h (local, no download).
#include <stdint.h>

struct LayoutItem;

void tasksWidget(LayoutItem* item);
void noteWidget(LayoutItem* item);
void birthdaysWidget(LayoutItem* item);
void countdownWidget(LayoutItem* item);  // stage 10

