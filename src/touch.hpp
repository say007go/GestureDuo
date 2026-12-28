
#define NOMINMAX
#include <windows.h>
extern "C" {
#include <hidsdi.h>
}
#include "matcher.hpp"
#include <map>
#include <windowsx.h>
using namespace duo;
using namespace std;
struct Contact {
  ULONG id;
  duo::Point p;
  bool down;
};
struct Track {
  ULONG id;
  Stroke path;
};
vector<Track> tracks;
// Two contacts belong to Windows unless exactly one makes a deliberate stroke.
// The sampler already drops movement below 20 HID units. Never classify a
// second sampled stroke as stationary: this avoids stealing slow pinch
// gestures.
bool customTouch(const Hand &h) {
  if (h.size() < 2)
    return false;
  if (h.size() > 2)
    return true;
  const bool firstFixed = h[0].size() == 1;
  if (firstFixed == (h[1].size() == 1))
    return false;
  const auto &moving = h[firstFixed ? 1 : 0];
  for (auto p : moving)
    if (duo::distance(p, moving.front()) >= 60)
      return true;
  return false;
}
wstring title = L"请在触控板上做手势", detail = L"尝试固定右指，用左指向左划动";
void received(HWND, const Hand &);
bool released = false;
void frame(HWND w, const vector<Contact> &contacts) {
  bool any = false, up = false;
  for (auto c : contacts)
    if (c.down)
      any = true;
  if (released) {
    if (!any)
      released = false;
    return;
  }
  for (auto c : contacts) {
    auto it = find_if(tracks.begin(), tracks.end(),
                      [&](auto &t) { return t.id == c.id; });
    if (!c.down) {
      if (it != tracks.end())
        up = true;
      continue;
    }
    if (it == tracks.end()) {
      if (tracks.size() < 10)
        tracks.push_back({c.id, {c.p}});
    } else if (it->path.size() < 1024)
      sample(it->path, c.p);
  }
  for (auto &t : tracks)
    if (none_of(contacts.begin(), contacts.end(),
                [&](auto &c) { return c.id == t.id && c.down; }))
      up = true;
  if (!up)
    return;
  if (tracks.size() >= 2) {
    stable_sort(tracks.begin(), tracks.end(),
                [](auto &a, auto &b) { return a.path[0].x < b.path[0].x; });
    Hand shown;
    shown.reserve(tracks.size());
    for (auto &t : tracks) {
      shown.push_back(std::move(t.path));
    }
    if (customTouch(shown))
      received(w, shown);
  }
  tracks.clear();
  released = any;
}
struct Reader {
  vector<BYTE> data;
  HIDP_CAPS caps{};
  vector<USHORT> fingers;
  vector<Contact> pending;
  ULONG needed = 0;
  bool init(HANDLE h) {
    UINT size = 0;
    GetRawInputDeviceInfoW(h, RIDI_PREPARSEDDATA, nullptr, &size);
    if (!size)
      return false;
    data.resize(size);
    if (GetRawInputDeviceInfoW(h, RIDI_PREPARSEDDATA, data.data(), &size) ==
        UINT(-1))
      return false;
    auto pp = (PHIDP_PREPARSED_DATA)data.data();
    if (HidP_GetCaps(pp, &caps) != HIDP_STATUS_SUCCESS)
      return false;
    ULONG n = caps.NumberLinkCollectionNodes;
    vector<HIDP_LINK_COLLECTION_NODE> nodes(n);
    if (HidP_GetLinkCollectionNodes(nodes.data(), &n, pp) !=
        HIDP_STATUS_SUCCESS)
      return false;
    for (USHORT i = 1; i < n; i++)
      if (nodes[i].LinkUsagePage == 13 && nodes[i].LinkUsage == 34)
        fingers.push_back(i);
    return !fingers.empty();
  }
  void read(HWND w, PCHAR report, ULONG len) {
    auto pp = (PHIDP_PREPARSED_DATA)data.data();
    auto value = [&](USHORT page, USHORT node, USHORT usage, ULONG &v) {
      return HidP_GetUsageValue(HidP_Input, page, node, usage, &v, pp, report,
                                len) == HIDP_STATUS_SUCCESS;
    };
    ULONG count = 0;
    if (!value(13, 0, 0x54, count) || count > 32)
      return;
    if (count) {
      pending.clear();
      needed = count;
    }
    if (!needed) {
      frame(w, {});
      return;
    }
    for (auto node : fingers) {
      ULONG id = 0, x = 0, y = 0;
      if (!value(13, node, 0x51, id) || !value(1, node, 48, x) ||
          !value(1, node, 49, y))
        continue;
      USAGE u[32];
      ULONG n = 32;
      if (HidP_GetUsages(HidP_Input, 13, node, u, &n, pp, report, len) !=
          HIDP_STATUS_SUCCESS)
        continue;
      pending.push_back(
          {id, {double(x), double(y)}, find(u, u + n, 0x42) != u + n});
      if (pending.size() == needed) {
        frame(w, pending);
        needed = 0;
        pending.clear();
        break;
      }
    }
  }
};
Reader reader;
HANDLE device = nullptr;
void input(HWND w, HRAWINPUT h) {
  UINT n = 0;
  GetRawInputData(h, RID_INPUT, nullptr, &n, sizeof(RAWINPUTHEADER));
  static vector<BYTE> buf;
  buf.resize(n);
  if (!n || GetRawInputData(h, RID_INPUT, buf.data(), &n,
                            sizeof(RAWINPUTHEADER)) != n)
    return;
  auto r = (RAWINPUT *)buf.data();
  if (r->header.dwType != RIM_TYPEHID)
    return;
  if (device != r->header.hDevice) {
    reader = Reader{};
    device = r->header.hDevice;
    tracks.clear();
    released = false;
    if (!reader.init(device)) {
      title = L"无法解析触控板报告";
      detail = L"未找到可用的 HID 手指集合";
      if (w)
        InvalidateRect(w, nullptr, FALSE);
      return;
    }
  }
  auto &hid = r->data.hid;
  for (DWORD i = 0; i < hid.dwCount; ++i)
    reader.read(w, (PCHAR)hid.bRawData + i * hid.dwSizeHid, hid.dwSizeHid);
}
