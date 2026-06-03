#ifndef DRAW_SFML_H
#define DRAW_SFML_H

#include <SFML/Graphics.hpp> // ✅ SFML 3.0.0 zorunlu
// --- SFML 3.0.0 backward compatibility patch ---
static inline sf::Vertex make_vertex(const sf::Vector2f &pos, const sf::Color &color)
{
    sf::Vertex v;
    v.position = pos;
    v.color = color;
    return v;
}

#include <vector>
#include <cmath>
#include <string>
#include <tuple>

// ─────────────────────────────────────────────
// Basit geometri tipleri
// ─────────────────────────────────────────────

struct Point
{
    double x{0.0};
    double y{0.0};
};

struct Line
{
    Point p;       // doğrunun geçtiği nokta
    Point dir;     // yön vektörü (normalize edilmiş)
    int count = 0; // o doğruya ait nokta sayısı
    Point p_start; // o doğruyu oluşturan en uzak ilk nokta
    Point p_end;   // o doğruyu oluşturan en uzak son nokta
};

struct Intersection
{
    Point p;         // kesişim noktası
    int line1;       // 1. doğrunun indeksi
    int line2;       // 2. doğrunun indeksi
    double angle;    // doğrular arasındaki açı (radyan veya derece)
    double distance; // robot (0,0) noktasına mesafe
};

// SFML ile çizim fonksiyonları

// Ana sahneyi çizer (noktalar, doğrular, kesişimler)
void draw_with_sfml(const std::vector<Point> &pts,
                    const std::vector<Line> &lines,
                    const std::vector<Intersection> &intersections);

// Sağ üstte bilgi kutusu (HUD)
void draw_info_box(sf::RenderWindow &window,
                   const std::vector<Point> &points,
                   const std::vector<Line> &lines,
                   const std::vector<Intersection> &intersections,
                   double angle_thresh_deg,
                   double min_dist);

#endif // DRAW_SFML_H
