#include "ProfileStore.h"

#include <memory>
#include <new>

#include "../../app.h"
#include "../personal/UserStore.h"

static_assert(profiles::TPL_MAX == CFG_LAYOUT_MAX && profiles::BOXES_MAX == CFG_LAYOUT_BOXES_MAX &&
                  profiles::WINDOWS_MAX == CFG_SCREEN_WINDOWS_MAX && profiles::SCREEN_NAME_MAX == CFG_SCREEN_NAME_MAX,
              "Profiles.h sizes = app.h sizes");

namespace {
template <size_t N>
void put(char (&dst)[N], const char* src) {
  snprintf(dst, N, "%s", src);
}
}  // namespace

void currentLook(profiles::Look& l) {
  put(l.tpl, layout_template);
  put(l.boxes, layout_boxes);
  l.show = widget_show_mask;
  l.count = screen_count;
  for (int i = 0; i < 3; i++) put(l.scr[i], screen_layout[i]);
  put(l.win, screen_windows);
  for (int i = 0; i < 4; i++) put(l.names[i], screen_names[i]);
  l.sleep = sleep_on;
  l.pic = picture_on;
}

void applyLook(const profiles::Look& l) {
  put(layout_template, l.tpl);
  put(layout_boxes, l.boxes);
  widget_show_mask = l.show;
  screen_count = l.count;
  for (int i = 0; i < 3; i++) put(screen_layout[i], l.scr[i]);
  put(screen_windows, l.win);
  for (int i = 0; i < 4; i++) put(screen_names[i], l.names[i]);
  sleep_on = l.sleep;
  picture_on = l.pic;
}

bool loadOwnProfiles(profiles::OwnList& out) {
  std::unique_ptr<char[]> buf(new (std::nothrow) char[profiles::FILE_MAX]);
  if (!buf) {
    profiles::clearList(out);
    return false;
  }
  const size_t n = readUserFile(PROFILES_FILE, buf.get(), profiles::FILE_MAX);
  buf[n < profiles::FILE_MAX ? n : profiles::FILE_MAX - 1] = '\0';
  if (!n) {
    profiles::clearList(out);
    return !userFileExists(PROFILES_FILE);  // none yet; a file that couldn't be read is an error
  }
  return profiles::readOwn(buf.get(), out);  // a broken or newer file: false (never overwritten)
}

bool saveOwnProfiles(const profiles::OwnList& list) {
  std::unique_ptr<char[]> buf(new (std::nothrow) char[profiles::FILE_MAX]);
  if (!buf) return false;
  const size_t n = profiles::writeOwn(list, buf.get(), profiles::FILE_MAX);
  return n && writeUserFile(PROFILES_FILE, buf.get(), n);
}

bool profileChanged() {
  if (!profile_active) return false;
  std::unique_ptr<profiles::Look> now(new (std::nothrow) profiles::Look());
  if (!now) return false;
  currentLook(*now);
  return profiles::lookHash(*now) != profile_sig;
}
