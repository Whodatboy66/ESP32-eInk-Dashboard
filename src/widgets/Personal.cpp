#include "Personal.h"

#include <stdio.h>
#include <string.h>

#include "../personal/UserStore.h"
#include "../ui/Canvas.h"
#include "../ui/SparseFont.h"
#include "BirthdayText.h"
#include "TextFit.h"
#include "Widgets.h"

using namespace personal;

namespace {

constexpr int FIRST_LINE = 18; // baseline of the first line below the top

int spanWidth(const char* s, int len) {  // the width of the first len bytes of s
  char buf[256];
  if (len >= (int)sizeof(buf)) len = sizeof(buf) - 1;
  memcpy(buf, s, len);
  buf[len] = '\0';
  return getSparseStringWidth(&epaperFont, buf);
}

int linesThatFit(const LayoutItem* item) {
  int n = (item->Height - FIRST_LINE + LIST_LINE_H - 4) / LIST_LINE_H;
  return n < 1 ? 1 : n;
}

}  // namespace

void tasksWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::WTasks));
  item = &body;
  const TaskList& list = userTasks();
  Date today = localToday();
  int order[MAX_TASKS];
  int open = openTaskOrder(list, today, order, MAX_TASKS);
  int y = item->PosY + FIRST_LINE;
  const int x = item->PosX, right = item->PosX + item->Width - 16;  // clear of the neighbor
  if (open == 0) {
    drawSparseString(&epaperFont, x, y, tr(list.count ? i18n::S::TasksAllDone : i18n::S::TasksNone), GxEPD_BLACK);
    return;
  }
  int maxLines = linesThatFit(item);
  int shown = open <= maxLines ? open : maxLines - 1;  // the last line says how many more
  for (int i = 0; i < shown; i++) {
    const Task& t = list.items[order[i]];
    canvas().drawRect(x + 1, y - 13, 13, 13, GxEPD_BLACK);
    if (t.prio == PRIO_HIGH) canvas().fillRect(x + 4, y - 10, 7, 7, GxEPD_BLACK);  // high priority: filled
    char label[16];
    bool overdue;
    dueLabel(t, today, label, sizeof(label), &overdue, ui_lang);
    int labelW = 0;
    if (label[0]) {
      if (overdue) {
        labelW = drawInverted(right, y, label);
      } else {
        labelW = getSparseStringWidth(&epaperFont, label);
        drawSparseString(&epaperFont, right - labelW, y, label, GxEPD_BLACK);
      }
      labelW += 8;
    }
    drawFittedString(x + 20, y, right - labelW - (x + 20), t.title, GxEPD_BLACK);
    y += LIST_LINE_H;
  }
  if (shown < open) {
    char more[24];
    snprintf(more, sizeof(more), tr(i18n::S::TasksMore), open - shown);
    drawSparseString(&epaperFont, x + 20, y, more, GxEPD_BLACK);
  }
}

void noteWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::WNote));
  item = &body;
  const char* text = userNote();
  int x = item->PosX, y = item->PosY + FIRST_LINE;
  int maxWidth = item->Width - 8;
  if (!text[0]) {
    drawSparseString(&epaperFont, x, y, tr(i18n::S::NoteNone), GxEPD_BLACK);
    return;
  }
  constexpr int MAX_LINES = 20;
  TextLine lines[MAX_LINES];
  int maxLines = linesThatFit(item);
  if (maxLines > MAX_LINES) maxLines = MAX_LINES;
  bool cut = false;
  int n = wrapText(text, maxWidth, spanWidth, lines, maxLines, &cut);
  for (int i = 0; i < n; i++) {
    char buf[256];
    int len = lines[i].len < (int)sizeof(buf) - 4 ? lines[i].len : (int)sizeof(buf) - 4;
    memcpy(buf, text + lines[i].start, len);
    buf[len] = '\0';
    if (cut && i == n - 1) {
      // Text left over: the last line ends with "…".
      strcat(buf, " \xE2\x80\xA6");
      drawFittedString(x, y, maxWidth, buf, GxEPD_BLACK);
    } else {
      drawSparseString(&epaperFont, x, y, buf, GxEPD_BLACK);
    }
    y += LIST_LINE_H;
  }
}

void birthdaysWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::WBirthdays));
  item = &body;
  Date today = localToday();
  Upcoming up[MAX_BIRTHDAYS];
  int n = upcomingBirthdays(userBirthdays(), userFeedBirthdays(), today, up, MAX_BIRTHDAYS, BDAY_HORIZON_DAYS,
                            &userCalBirthdays());
  int x = item->PosX, y = item->PosY + FIRST_LINE;
  int right = item->PosX + item->Width - 6;
  if (n == 0) {
    drawSparseString(&epaperFont, x, y, tr(today.valid() ? i18n::S::BdayNone : i18n::S::WBirthdays), GxEPD_BLACK);
    return;
  }
  int maxLines = linesThatFit(item);
  const int labelCol = 92;  // "Tomorrow", "in 12 T." fit
  for (int i = 0; i < n && i < maxLines; i++) {
    char label[16];
    if (up[i].days <= 1 || up[i].days > 14) {
      if (up[i].days <= 1) daysLabel(up[i].days, label, sizeof(label), ui_lang);
      else snprintf(label, sizeof(label), "%d.%d.", up[i].date.d, up[i].date.m);
    } else {
      daysLabel(up[i].days, label, sizeof(label), ui_lang);
    }
    if (up[i].days == 0) {
      int w = getSparseStringWidth(&epaperFont, label);
      drawInverted(x + 3 + w, y, label);
    } else {
      drawSparseString(&epaperFont, x, y, label, GxEPD_BLACK);
    }
    char name[96];  // the age always stays visible: "Lennart K. (30)" (BirthdayText.h)
    bdaytext::fit(up[i].who->name, up[i].age, nullptr, right - (x + labelCol),
                  [](const char* s) { return static_cast<int>(getSparseStringWidth(&epaperFont, s)); }, name, sizeof(name));
    drawFittedString(x + labelCol, y, right - (x + labelCol), name, GxEPD_BLACK);
    y += LIST_LINE_H;
  }
}

// Stage 10, the countdown box: the entries still to come, nearest first, one a line ("Noch 17 Tage
// bis Urlaub", "Morgen: Omas 80.", today's in a black box).
void countdownWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::WCountdown));
  item = &body;
  const Date today = localToday();
  const CountdownList& list = userCountdowns();
  int order[MAX_COUNTDOWNS], n = 0;
  for (int i = 0; i < list.count; i++)
    if (today.valid() && dayNumber(list.items[i].date) >= dayNumber(today)) order[n++] = i;
  for (int i = 1; i < n; i++)  // by date (three entries at most)
    for (int j = i; j > 0 && dayNumber(list.items[order[j]].date) < dayNumber(list.items[order[j - 1]].date); j--) {
      const int t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
    }
  int y = item->PosY + FIRST_LINE;
  if (!n) {
    drawSparseString(&epaperFont, item->PosX, y, tr(i18n::S::CdNone), GxEPD_BLACK);
    return;
  }
  for (int k = 0; k < n && k < linesThatFit(item); k++, y += LIST_LINE_H) {
    const Countdown& c = list.items[order[k]];
    char text[128];
    countdownText(c, today, ui_lang, text, sizeof(text));
    if (dayNumber(c.date) == dayNumber(today)) {  // in a black box, shortened to the box first
      char fitted[160];
      fitToWidth(text, item->Width - 12, fitted, sizeof(fitted));
      drawInverted(item->PosX + 3 + getSparseStringWidth(&epaperFont, fitted), y, fitted);
    } else {
      drawFittedString(item->PosX, y, item->Width - 6, text, GxEPD_BLACK);
    }
  }
}
