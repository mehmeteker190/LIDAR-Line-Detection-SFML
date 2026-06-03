#include "draw_sfml.h"
#include <SFML/Graphics.hpp>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <algorithm> // std::min, std::max
#include <random>

using namespace std;

// Dünya -> ekran dönüşümü (yukarı pozitif için -y)
static inline sf::Vector2f world_to_screen(const Point &p, float scale, sf::Vector2f offset)
{
    return {
        static_cast<float>(p.x * scale) + offset.x,
        static_cast<float>(-p.y * scale) + offset.y};
}
// Sağ üst bilgi kutusu (HUD) — SFML 3.0.0, u8 YOK, doğru UTF-8 işaretler
static void draw_info_box(sf::RenderWindow &window,
                          const std::vector<Point> &points,
                          const std::vector<Line> &lines,
                          const std::vector<Intersection> &intersections,
                          float scale,
                          sf::Vector2f offset)
{
    // -- statik font ve işaretler
    static sf::Font font;
    static bool fontLoaded = false;
    if (!fontLoaded)
    {
        [[maybe_unused]] bool ok = font.openFromFile("C:/Windows/Fonts/segoeui.ttf"); // modern Windows font
        fontLoaded = true;
    }
    // UTF-8 işaretleri (° = C2 B0,  ∩ = E2 88 A9) — u8 KULLANMADAN:
    static const sf::String DEG = sf::String::fromUtf8("\xC2\xB0", "\xC2\xB0" + 2);
    static const sf::String CAP = sf::String::fromUtf8("\xE2\x88\xA9", "\xE2\x88\xA9" + 3);

    // -- tek seferlik şekiller
    static sf::Text text(font);
    static sf::RectangleShape box({280.f, 200.f});
    static bool init = false;
    if (!init)
    {
        text.setCharacterSize(20);
        text.setFillColor(sf::Color::White);
        box.setFillColor(sf::Color(25, 25, 25, 160)); // biraz daha açık, yarı saydam
        box.setOutlineThickness(0);                   // kenarlık kaldırıldı
        init = true;
    }

    // -- en yakın kesişim
    double min_dist = 0.0;
    double nearest_angle = 0.0;
    int l1 = -1, l2 = -1;
    if (!intersections.empty())
    {
        const Intersection *best = &intersections[0];
        min_dist = best->distance;
        for (const auto &I : intersections)
            if (I.distance < min_dist)
            {
                min_dist = I.distance;
                best = &I;
            }
        nearest_angle = best->angle; // HAZIR açı
        l1 = best->line1 + 1;
        l2 = best->line2 + 1;
    }

    // -- konum
    const auto ws = window.getSize();
    const float margin = 20.f;

    // kutu sağ üstte kalsın
    const float vertical_offset = 60.f;   // aşağı kayma
    const float horizontal_offset = 50.f; // sola kayma (~1.5 cm)

    box.setPosition({float(ws.x) - box.getSize().x - margin - horizontal_offset,
                     margin + vertical_offset});

    // yazılar legend'in altına gelsin
    // legend 3 satır yüksekliğinde (~60 px), bu yüzden 70.f offset uygundur
    text.setPosition({box.getPosition().x + 10.f, box.getPosition().y + 70.f});

    // -- içeriği sf::String olarak kur (ASCII parçaları fromUtf8 ile çevrilir)
    sf::String out;
    auto add = [&](const std::string &ascii)
    { out += sf::String::fromUtf8(ascii.begin(), ascii.end()); };

    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2);

    // 👇 add() fonksiyonunu doğrudan kullanarak satır ekle
    add("Toplam Nokta: " + std::to_string(points.size()) + "\n");
    add("Dogru Sayisi: " + std::to_string(lines.size()) + "\n");
    add("Kesisim Sayisi: " + std::to_string(intersections.size()) + "\n");

    if (!intersections.empty())
    {
        // En yakın kesişimin verilerini yaz
        ss.str("");
        ss.clear();
        ss << "En Yakin Mesafe: " << min_dist << " m\n";
        add(ss.str());

        ss.str("");
        ss.clear();
        ss << "En Yakin Aci: " << nearest_angle;
        add(ss.str());
        out += DEG; // ° işareti

        // d1 ∩ d2 formatı
        add(" (d" + std::to_string(l1) + " ");
        out += CAP;
        add(" d" + std::to_string(l2) + ")");
    }

    // En son yazıyı SFML metnine ata
    text.setString(out);

    // --- HUD sembolleri (kutunun en üst kısmında) ---
    const float iconRadius = 5.f;
    const float labelOffsetX = 18.f;
    const float rowSpacing = 20.f;

    // Kutunun üst kısmı
    const float baseX = box.getPosition().x + 20.f;
    const float baseY = box.getPosition().y + 15.f; // üstten 15 px

    // --- HUD ikonları (Kesişimler, Robot, Tüm Noktalar) ---
    // LegendItem'ı draw_sfml.h'a taşıdıysan bu struct'ı burada tekrar tanımlama.
    struct LegendItem
    {
        sf::Color color;
        std::string label;
    };

    std::vector<LegendItem> legends = {
        {sf::Color::Magenta, "Kesisimler"},
        {sf::Color::Red, "Robot"},
        {sf::Color(180, 180, 180), "Tum Noktalar"}};

    for (size_t i = 0; i < legends.size(); ++i)
    {
        float y = baseY + static_cast<float>(i) * rowSpacing;

        // Nokta
        sf::CircleShape dot(iconRadius);
        dot.setFillColor(legends[i].color);
        dot.setOrigin({iconRadius, iconRadius}); // SFML 3: setOrigin(Vector2f)
        dot.setPosition({baseX, y});             // SFML 3: setPosition(Vector2f)
        window.draw(dot);

        // Etiket
        sf::Text label(font);
        label.setString(legends[i].label);
        label.setCharacterSize(20);
        label.setFillColor(sf::Color::White);

        auto b = label.getLocalBounds(); // SFML 3: FloatRect {position,size}
        label.setOrigin({0.f, b.position.y + b.size.y * 0.5f});
        label.setPosition({baseX + labelOffsetX, y});
        window.draw(label);
    }

    // Çizimler (önce kutu, sonra semboller, sonra yazı)
    window.draw(text);

    // --- ROBOT (0,0) → EN YAKIN KESİŞİM: kırmızı kesikli çizgi ---
    if (!intersections.empty())
    {
        // En yakını tekrar seç (yukarıda zaten min_dist bulundu; güvenli olsun diye tekrar)
        const Intersection *nearest = &intersections[0];
        for (const auto &I : intersections)
            if (I.distance < nearest->distance)
                nearest = &I;

        // Ekran koordinatları
        sf::Vector2f robotPos = world_to_screen({0.0, 0.0}, scale, offset);
        sf::Vector2f targetPos = world_to_screen(nearest->p, scale, offset);

        // Kesikli çizgi parametreleri
        const int segments = 40;      // “dash” sayısı
        const float dashRatio = 0.5f; // 0.5 => yarı çiz, yarı boşluk

        for (int i = 0; i < segments; ++i)
        {
            float t1 = static_cast<float>(i) / segments;
            float t2 = static_cast<float>(i) / segments + dashRatio / segments;
            if (t2 > 1.f)
                t2 = 1.f;

            sf::Vector2f a = {
                robotPos.x + (targetPos.x - robotPos.x) * t1,
                robotPos.y + (targetPos.y - robotPos.y) * t1};
            sf::Vector2f b = {
                robotPos.x + (targetPos.x - robotPos.x) * t2,
                robotPos.y + (targetPos.y - robotPos.y) * t2};

            sf::Vertex seg[2];
            seg[0].position = a;
            seg[0].color = sf::Color::Red;
            seg[1].position = b;
            seg[1].color = sf::Color::Red;

            window.draw(seg, 2, sf::PrimitiveType::Lines);
        }
    }
}

void draw_with_sfml(const vector<Point> &pts,
                    const vector<Line> &lines,
                    const vector<Intersection> &intersections)

{
    {
        cout << "[SFML] Gorsellestirme baslatiliyor..." << endl;

        // Masaüstü çözünürlüğü
        const auto desktop = sf::VideoMode::getDesktopMode();
        const unsigned width = desktop.size.x;
        const unsigned height = desktop.size.y;

        // Ölçek/offset (robotu merkezde tut)
        float scale = 150.f;
        sf::Vector2f offset{width / 2.f, height / 2.f};

        // Başlangıçta büyük pencere (tam ekran değil)
        sf::RenderWindow window(sf::VideoMode({width, height}),
                                "LIDAR Veri Analizi (SFML)",
                                sf::Style::Default);
        window.setFramerateLimit(60);
        window.setPosition({0, 0});

        cout << "[SFML] Pencere boyutu: " << width << "x" << height << endl;

        // LIDAR noktaları
        sf::VertexArray lidar_points(sf::PrimitiveType::Points, pts.size());
        for (size_t i = 0; i < pts.size(); ++i)
        {
            auto pos = world_to_screen(pts[i], scale, offset);
            lidar_points[i].position = pos;
            lidar_points[i].color = sf::Color(220, 220, 220);
        }

        // 🔹 Parlak ve canlı doğru renkleri (her çalıştırmada farklı)
        std::vector<sf::Color> colors;
        {
            std::mt19937 rng(static_cast<unsigned>(
                std::chrono::high_resolution_clock::now().time_since_epoch().count()));
            std::uniform_int_distribution<int> distBright(180, 255); // canlı tonlar
            std::uniform_int_distribution<int> distDark(0, 100);     // kontrast için küçük değerler

            const int renkSayisi = 12;

            for (int i = 0; i < renkSayisi; ++i)
            {
                int r, g, b;

                // Rastgele bir kanalı koyu, diğer ikisini çok parlak seç
                int pattern = i % 3;
                if (pattern == 0)
                {
                    r = distDark(rng);
                    g = distBright(rng);
                    b = distBright(rng);
                } // camgöbeği, turkuaz
                else if (pattern == 1)
                {
                    r = distBright(rng);
                    g = distDark(rng);
                    b = distBright(rng);
                } // mor, pembe
                else
                {
                    r = distBright(rng);
                    g = distBright(rng);
                    b = distDark(rng);
                } // sarı, açık yeşil

                colors.emplace_back(r, g, b);
            }

            // Karıştır, her çalıştırmada farklı sırada gelsin
            std::shuffle(colors.begin(), colors.end(), rng);
        }

        // Font & yazılar
        sf::Font font;
        bool font_ok = font.openFromFile("arial.ttf"); // SFML 3: openFromFile
        if (!font_ok)
            cerr << "[UYARI] 'arial.ttf' yüklenemedi, metinler gizlenecek." << endl;

        // Yazı objesi (sadece font başarıyla yüklendiyse oluştur)
        std::unique_ptr<sf::Text> info;
        if (font_ok)
        {
            // SFML 3: create() ile text oluşturmak güvenli yoldur
            info = std::make_unique<sf::Text>(font);
            info->setString("Bilgi");
            info->setCharacterSize(18);
            info->setFillColor(sf::Color::White);
            info->setPosition({10.f, 10.f});
        }

        cout << "[SFML] ESC ile cikabilirsiniz. F11: tam ekran/pencere gecisi." << endl;

        bool fullscreen = false;                    // geçerli mod
        sf::Vector2u oldSize = window.getSize();    // pencere moduna dönerken
        sf::Vector2i oldPos = window.getPosition(); // pencere moduna dönerken

        static bool dragging = false;
        while (window.isOpen())
        {
            // SFML 3: optional event
            while (auto ev = window.pollEvent())
            {
                if (ev->is<sf::Event::Closed>())
                {
                    window.close();
                }
                else if (ev->is<sf::Event::KeyPressed>())
                {
                    const auto *kp = ev->getIf<sf::Event::KeyPressed>();
                    if (!kp)
                        continue;

                    if (kp->code == sf::Keyboard::Key::Escape)
                    {
                        window.close();
                    }
                    else if (kp->code == sf::Keyboard::Key::F11)
                    {
                        // Geçişten önce pencere modundaki boyut/konumu sakla
                        if (!fullscreen)
                        {
                            oldSize = window.getSize();
                            oldPos = window.getPosition();
                        }

                        fullscreen = !fullscreen;

                        window.close();

                        if (fullscreen)
                        {
                            sf::RenderWindow newWin(
                                sf::VideoMode::getDesktopMode(), // ekran çözünürlüğü
                                "LIDAR Veri Analizi (SFML)",
                                sf::Style::None // Fullscreen yerine None kullan
                            );
                            newWin.setPosition({0, 0});
                            newWin.setFramerateLimit(60);
                            window = std::move(newWin);
                        }
                        else
                        {
                            sf::RenderWindow newWin(sf::VideoMode({oldSize.x, oldSize.y}),
                                                    "LIDAR Veri Analizi (SFML)",
                                                    sf::Style::Default);

                            newWin.setFramerateLimit(60);
                            newWin.setPosition(oldPos);
                            window = std::move(newWin);
                        }
                    }
                }
                // -------------------------------
                // Zoom ve Pan kontrolü (SFML 3.0.0)
                // -------------------------------

                static sf::Vector2f lastMouse;

                // Zoom sınırları
                const float ZOOM_MIN = 150.f; // en uzak (başlangıç)
                const float ZOOM_MAX = 300.f; // en yakın (maksimum zoom in)

                // Fare tekeri ile ZOOM
                if (const auto *mw = ev->getIf<sf::Event::MouseWheelScrolled>())
                {
                    if (mw->delta > 0)
                        scale *= 1.1f; // teker yukarı → yakınlaş
                    else
                        scale /= 1.1f; // teker aşağı → uzaklaş

                    // 🔒 Zoom sınırları
                    scale = std::clamp(scale, ZOOM_MIN, ZOOM_MAX);
                }

                // Sol tuş basılınca sürükleme başlat
                if (const auto *mbp = ev->getIf<sf::Event::MouseButtonPressed>())
                {
                    if (mbp->button == sf::Mouse::Button::Left)
                    {
                        dragging = true;
                        lastMouse = sf::Vector2f{
                            static_cast<float>(mbp->position.x),
                            static_cast<float>(mbp->position.y)};
                    }
                }

                // Sol tuş bırakılınca durdur
                if (const auto *mbr = ev->getIf<sf::Event::MouseButtonReleased>())
                {
                    if (mbr->button == sf::Mouse::Button::Left)
                        dragging = false;
                }

                // Fare hareket ederken kamera kaydırma
                if (const auto *mm = ev->getIf<sf::Event::MouseMoved>())
                {
                    if (dragging)
                    {
                        sf::Vector2f cur{
                            static_cast<float>(mm->position.x),
                            static_cast<float>(mm->position.y)};
                        sf::Vector2f delta = cur - lastMouse;
                        lastMouse = cur;
                        offset += delta;

                        // 🔒 Kamera sınırları
                        const float maxPan = 150.f;
                        offset.x = std::clamp(offset.x, width / 2.f - maxPan, width / 2.f + maxPan);
                        offset.y = std::clamp(offset.y, height / 2.f - maxPan, height / 2.f + maxPan);
                    }
                }
            }

            window.clear(sf::Color(40, 40, 40));
            // === KESİŞİM NOKTALARI (her kare) ===
            sf::CircleShape dot(5.f);
            dot.setOrigin({5.f, 5.f});
            dot.setFillColor(sf::Color::Magenta);
            for (const auto &I : intersections)
            {
                sf::Vector2f pos = world_to_screen(I.p, scale, offset);
                dot.setPosition(pos);
                window.draw(dot);
            }

            // === ROBOT (her kare) ===
            sf::CircleShape robot(8.f);
            robot.setOrigin({8.f, 8.f});
            robot.setFillColor(sf::Color::Red);
            sf::Vector2f robotPos = world_to_screen({0.0, 0.0}, scale, offset);
            robot.setPosition(robotPos);
            window.draw(robot);

            for (size_t i = 0; i < pts.size(); ++i)
                lidar_points[i].position = world_to_screen(pts[i], scale, offset);

            // Izgara (100 px aralık)
            // === Izgara (Grid) ===
            // Dünya koordinat sistemine göre çizilir; zoom/pan etkilenir
            const int gridCount = 20; // ±20 birimlik alan (yaklaşık 40 kare)
            const float step = 1.0f;  // 1 birim aralık (örnek olarak 100 px civarı)
            const sf::Color gridColor(60, 60, 60);

            // --- Dikey çizgiler (X ekseni boyunca) ---
            for (int i = -gridCount; i <= gridCount; ++i)
            {
                Point a{static_cast<double>(i * step), -gridCount * step};
                Point b{static_cast<double>(i * step), gridCount * step};

                sf::Vertex axis[] = {
                    make_vertex(world_to_screen(a, scale, offset), gridColor),
                    make_vertex(world_to_screen(b, scale, offset), gridColor)};
                window.draw(axis, 2, sf::PrimitiveType::Lines);
            }

            // --- Yatay çizgiler (Y ekseni boyunca) ---
            for (int j = -gridCount; j <= gridCount; ++j)
            {
                Point a{-gridCount * step, static_cast<double>(j * step)};
                Point b{gridCount * step, static_cast<double>(j * step)};

                sf::Vector2f pa = world_to_screen(a, scale, offset);
                sf::Vector2f pb = world_to_screen(b, scale, offset);

                sf::Vertex line[2];
                line[0].position = pa;
                line[0].color = gridColor;
                line[1].position = pb;
                line[1].color = gridColor;

                window.draw(line, 2, sf::PrimitiveType::Lines);
            }

            // --- Ana eksen çizgileri (X=0 ve Y=0) ---
            // X-Y eksen renkleri (gridColor’dan farklı)
            const sf::Color axisColor(100, 100, 100);

            // X ekseni (y = 0)
            {
                Point a{-gridCount * step, 0.0};
                Point b{gridCount * step, 0.0};

                sf::Vertex axis[2];
                axis[0].position = world_to_screen(a, scale, offset);
                axis[0].color = axisColor;
                axis[1].position = world_to_screen(b, scale, offset);
                axis[1].color = axisColor;

                window.draw(axis, 2, sf::PrimitiveType::Lines);
            }

            // Y ekseni (x = 0)
            {
                Point a{0.0, -gridCount * step};
                Point b{0.0, gridCount * step};

                sf::Vertex axis[2];
                axis[0].position = world_to_screen(a, scale, offset);
                axis[0].color = axisColor;
                axis[1].position = world_to_screen(b, scale, offset);
                axis[1].color = axisColor;

                window.draw(axis, 2, sf::PrimitiveType::Lines);
            }

            if (!pts.empty())
                window.draw(lidar_points);

            // Doğrular (her biri ±L kadar uzat)
            for (size_t i = 0; i < lines.size(); ++i)
            {
                const Point &p = lines[i].p;
                const Point &d = lines[i].dir;
                const double L = 3.0;

                Point a{p.x - d.x * L, p.y - d.y * L};
                Point b{p.x + d.x * L, p.y + d.y * L};

                auto pa = world_to_screen(a, scale, offset);
                auto pb = world_to_screen(b, scale, offset);

                sf::Vertex va, vb;
                va.position = pa;
                va.color = colors[i % colors.size()];
                vb.position = pb;
                vb.color = colors[i % colors.size()];

                sf::Vertex v[] = {va, vb};
                window.draw(v, 2, sf::PrimitiveType::Lines);
            }
            // Koordinat gösterimi (hover) – SFML 3.0.0 uyumlu

            // Koordinat gösterimi (hover)
            if (font_ok) // font başarıyla yüklendiyse
            {
                sf::Text coordText(font, sf::String(), 16); // ← DİKKAT: önce Font!
                coordText.setFillColor(sf::Color::Yellow);
                coordText.setOutlineColor(sf::Color::Black);
                coordText.setOutlineThickness(1.f);

                // Fare konumu (ekran)
                sf::Vector2i mousePos = sf::Mouse::getPosition(window);
                sf::Vector2f mouseScreen = {static_cast<float>(mousePos.x), static_cast<float>(mousePos.y)};

                // 1) Robot üstüne gelince (robot offset'te)
                float robotDist = std::hypot(mouseScreen.x - robot.getPosition().x,
                                             mouseScreen.y - robot.getPosition().y);
                if (robotDist < 10.f)
                {
                    coordText.setString("(0.00, 0.00) Robot");
                    sf::Vector2f rpos = robot.getPosition();
                    coordText.setPosition(sf::Vector2f(rpos.x + 14.f, rpos.y - 14.f));

                    window.draw(coordText);
                }
                bool intersection_hovered = false; // 🔥 kesişim hover durumu

                // 2) Kesişim noktaları üstüne gelince
                for (const auto &I : intersections)
                {
                    // Ekran koordinatını hesapla (her frame güncel)
                    sf::Vector2f pos = world_to_screen(I.p, scale, offset);

                    float d = std::hypot(mouseScreen.x - pos.x,
                                         mouseScreen.y - pos.y);
                    if (d < 12.f)
                    {
                        float wx = I.p.x;
                        float wy = I.p.y;

                        // 1️⃣ Üst satır: koordinat
                        std::ostringstream ss;
                        ss.setf(std::ios::fixed);
                        ss.precision(2);
                        ss << "(" << wx << ", " << wy << ")";
                        coordText.setString(ss.str());

                        coordText.setPosition({pos.x + 12.f, pos.y - 12.f});
                        window.draw(coordText);

                        // 2️⃣ Alt satır: hangi doğruların kesişimi
                        sf::Text intersectInfo(font, sf::String(), 16);
                        intersectInfo.setFillColor(sf::Color::Cyan);
                        intersectInfo.setOutlineColor(sf::Color::Black);
                        intersectInfo.setOutlineThickness(1.f);

                        std::ostringstream s2;
                        s2 << "(d" << (I.line1 + 1) << " ∩ d" << (I.line2 + 1) << ")";
                        std::string utf8 = s2.str();
                        intersectInfo.setString(sf::String::fromUtf8(utf8.begin(), utf8.end()));
                        intersectInfo.setPosition({pos.x + 12.f, pos.y + 6.f});
                        window.draw(intersectInfo);

                        // 3️⃣ Alt satır: açı bilgisi
                        sf::Text angleText(font, sf::String(), 16);
                        angleText.setFillColor(sf::Color(255, 180, 0));
                        angleText.setOutlineColor(sf::Color::Black);
                        angleText.setOutlineThickness(1.f);

                        std::ostringstream s3;
                        s3.setf(std::ios::fixed);
                        s3.precision(1);
                        s3 << I.angle << "°";
                        std::string utf8_angle = s3.str();
                        angleText.setString(sf::String::fromUtf8(utf8_angle.begin(), utf8_angle.end()));
                        angleText.setPosition({pos.x + 12.f, pos.y + 24.f});
                        window.draw(angleText);
                    }
                }

                // --- Doğruların üstüne gelince bilgi gösterimi ---
                if (font_ok && !intersection_hovered) // 🔥 sadece kesişim hover yoksa

                {
                    sf::Vector2i mousePos = sf::Mouse::getPosition(window);
                    sf::Vector2f mouseScreen = {static_cast<float>(mousePos.x), static_cast<float>(mousePos.y)};

                    for (size_t i = 0; i < lines.size(); ++i)
                    {
                        const Line &L = lines[i];

                        // Ekrandaki iki uç nokta (parametrik doğru)
                        Point A_w{L.p.x - L.dir.x * 3.0, L.p.y - L.dir.y * 3.0};
                        Point B_w{L.p.x + L.dir.x * 3.0, L.p.y + L.dir.y * 3.0};
                        sf::Vector2f A = world_to_screen(A_w, scale, offset);
                        sf::Vector2f B = world_to_screen(B_w, scale, offset);

                        // Fare–doğru mesafesi
                        sf::Vector2f AB = B - A;
                        sf::Vector2f AM = mouseScreen - A;
                        float len = std::sqrt(AB.x * AB.x + AB.y * AB.y);
                        if (len < 1e-6f)
                            continue;
                        float proj = (AM.x * AB.x + AM.y * AB.y) / len; // artık sınırlamıyoruz
                        sf::Vector2f closest = A + (AB / len) * proj;
                        float dist = std::hypot(mouseScreen.x - closest.x, mouseScreen.y - closest.y);

                        if (dist < 6.f) // yakınsa
                        {
                            // Doğru ortası
                            sf::Vector2f mid((A.x + B.x) / 2.f, (A.y + B.y) / 2.f);

                            double dx = L.p_end.x - L.p_start.x;
                            double dy = L.p_end.y - L.p_start.y;
                            double length = std::sqrt(dx * dx + dy * dy);

                            // 1️⃣ Doğru adı
                            sf::Text nameText(font, sf::String(), 16);
                            nameText.setFillColor(sf::Color::Cyan);
                            nameText.setOutlineColor(sf::Color::Black);
                            nameText.setOutlineThickness(1.f);
                            nameText.setString("d" + std::to_string(i + 1));
                            nameText.setPosition({mid.x + 10.f, mid.y - 20.f});

                            window.draw(nameText);

                            // 2️⃣ Uzunluk
                            sf::Text lenText(font, sf::String(), 16);
                            lenText.setFillColor(sf::Color::Yellow);
                            lenText.setOutlineColor(sf::Color::Black);
                            lenText.setOutlineThickness(1.f);
                            {
                                std::ostringstream ss;
                                ss << "Uzunluk: " << std::fixed << std::setprecision(2)
                                   << length << " m";
                                lenText.setString(ss.str());
                            }
                            lenText.setPosition({mid.x + 10.f, mid.y});

                            window.draw(lenText);

                            // 3️⃣ Nokta sayısı (gerçek inlier sayısı)
                            sf::Text inlierText(font, sf::String(), 16);
                            inlierText.setFillColor(sf::Color(255, 180, 0));
                            inlierText.setOutlineColor(sf::Color::Black);
                            inlierText.setOutlineThickness(1.f);
                            {
                                std::ostringstream s3;
                                s3 << "Nokta: " << L.count;
                                inlierText.setString(s3.str());
                            }
                            inlierText.setPosition(sf::Vector2f{mid.x + 10.f, mid.y + 20.f});
                            window.draw(inlierText);
                        }
                    }
                }
            }

            // 🔹 Sağ üst bilgi kutusu (HUD)
            // Eski: draw_info_box(window, pts, lines, intersections);
            draw_info_box(window, pts, lines, intersections, scale, offset);

            window.display();
        }

        cout << "[SFML] Cizim tamamlandi. " << endl;
    }
}