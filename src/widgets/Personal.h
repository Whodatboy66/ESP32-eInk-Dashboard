#pragma once
// The personal widgets: tasks, the note, birthdays, countdowns. Data from src/personal/UserStore.h (local, no download).
#include <stdint.h>

struct LayoutItem;

void tasksWidget(LayoutItem* item);
void noteWidget(LayoutItem* item);
void birthdaysWidget(LayoutItem* item);
void countdownWidget(LayoutItem* item);

