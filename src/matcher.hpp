#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
namespace duo {
struct Point {
  double x, y;
};
using Stroke = std::vector<Point>;
using Hand = std::vector<Stroke>;
inline double distance(Point p, Point q) {
  return std::hypot(p.x - q.x, p.y - q.y);
}
inline void sample(Stroke &s, Point p) {
  if (s.empty() || distance(s.back(), p) >= 20)
    s.push_back(p);
}
// Sample directions at equal intervals of arc length.
inline double compare(const Stroke &a, const Stroke &b) {
  if (a.size() < 2 || b.size() < 2)
    return a.size() == b.size() ? 100 : 0;
  auto directions = [](const Stroke &s) {
    std::vector<double> v;
    double total = 0;
    for (size_t i = 1; i < s.size(); ++i)
      total += distance(s[i - 1], s[i]);
    double end = 0;
    for (size_t i = 1; i < s.size(); ++i) {
      end += distance(s[i - 1], s[i]);
      double angle = std::atan2(s[i].y - s[i - 1].y, s[i].x - s[i - 1].x);
      while (v.size() < 100 && (v.size() + 0.5) * total / 100 < end)
        v.push_back(angle);
    }
    v.resize(100);
    return v;
  };
  auto x = directions(a), y = directions(b);
  double error = 0;
  for (int i = 0; i < 100; ++i)
    error += std::abs(std::remainder(x[i] - y[i], 6.28318530718));
  return 100 - error / 3.14159265359;
}
} // namespace duo
