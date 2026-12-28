#include "matcher.hpp"
#include <map>
#pragma once
#include <fstream>
#include <windowsx.h>

#include <array>
namespace mouse {
using namespace std;
using duo::Point;
using duo::Stroke;
// Read data only. Never dispatch MouseInc actions.
struct Json {
  wstring value;
  map<wstring, Json> obj;
  vector<Json> list;
  const Json &operator[](const wchar_t *key) const { return obj.at(key); }
};
struct Parser {
  wstring s;
  size_t i = 0;
  wchar_t peek() {
    while (i < s.size() && iswspace(s[i]))
      ++i;
    return s.at(i);
  }
  void expect(wchar_t c) {
    if (peek() != c)
      throw 1;
    ++i;
  }
  wstring str() {
    expect('"');
    wstring out;
    while (s.at(i) != '"') {
      wchar_t c = s.at(i++);
      if (c == '\\') {
        c = s.at(i++);
        if (c == 'u') {
          c = wchar_t(stoul(s.substr(i, 4), nullptr, 16));
          i += 4;
        }
      }
      out += c;
    }
    ++i;
    return out;
  }
  Json parse(int depth = 0) {
    if (depth > 48)
      throw 1;
    Json j;
    auto c = peek();
    if (c == '"')
      j.value = str();
    else if (c == '{' || c == '[') {
      ++i;
      auto close = c == '{' ? '}' : ']';
      while (peek() != close) {
        if (c == '{') {
          auto key = str();
          expect(':');
          j.obj[key] = parse(depth + 1);
        } else
          j.list.push_back(parse(depth + 1));
        if (peek() != ',')
          break;
        ++i;
      }
      expect(close);
    } else {
      size_t begin = i;
      while (i < s.size() && !iswspace(s[i]) && s[i] != ',' && s[i] != ']' &&
             s[i] != '}')
        ++i;
      if (begin == i)
        throw 1;
      j.value = s.substr(begin, i - begin);
    }
    return j;
  }
};
using Path = array<Point, 48>;
Path normalize(const Stroke &s) {
  Path a{};
  vector<double> len(s.size());
  for (size_t i = 1; i < s.size(); ++i)
    len[i] = len[i - 1] + duo::distance(s[i - 1], s[i]);
  size_t j = 1;
  Point mean{};
  for (size_t i = 0; i < a.size(); ++i) {
    double d = len.back() * i / (a.size() - 1);
    while (j + 1 < s.size() && len[j] < d)
      ++j;
    double t = (d - len[j - 1]) / max(1e-9, len[j] - len[j - 1]);
    auto p = s[j - 1], q = s[j];
    a[i] = {p.x + t * (q.x - p.x), p.y + t * (q.y - p.y)};
    mean.x += a[i].x / a.size();
    mean.y += a[i].y / a.size();
  }
  double r = 0;
  for (auto &p : a) {
    p.x -= mean.x;
    p.y -= mean.y;
    r += p.x * p.x + p.y * p.y;
  }
  r = sqrt(r / a.size());
  for (auto &p : a) {
    p.x /= max(r, 1e-9);
    p.y /= max(r, 1e-9);
  }
  return a;
}
} // namespace mouse

