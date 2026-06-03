// main.cpp — PROLAB-1 tam sürüm (GCC 14.2.0, SFML 3.0.0)
// Derleme: g++ main.cpp draw_sfml.cpp -O2 -std=c++20 -o lidar_proc -lsfml-graphics -lsfml-window -lsfml-system

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <limits>
#include <random>
#include <chrono>
#include <cstdlib>

#include "draw_sfml.h" // Point, Line, Intersection ve draw_with_sfml()

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace std;

/* -------------------- Yardımcılar -------------------- */
static inline string trim(const string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos)
        return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

/* -------------------- Basit TOML okuma -------------------- */
struct Scan
{
    double angle_min = 0, angle_max = 0, angle_increment = 0; // radyan
    double range_min = 0, range_max = 0;
    vector<double> ranges;
};

bool parse_toml(const string &path, Scan &out)
{
    ifstream ifs(path);
    if (!ifs)
    {
        cerr << "❌ Dosya acilamadi: " << path << "\n";
        return false;
    }
    string content((istreambuf_iterator<char>(ifs)), istreambuf_iterator<char>());

    auto find_double = [&](const string &key, double &dst) -> bool
    {
        size_t pos = content.find(key);
        if (pos == string::npos)
            return false;
        size_t eq = content.find('=', pos);
        if (eq == string::npos)
            return false;
        size_t start = eq + 1;
        size_t end = content.find_first_of(",\n\r", start);
        if (end == string::npos)
            end = content.size();

        string token = trim(content.substr(start, end - start));
        size_t cm = token.find('#');
        if (cm != string::npos)
            token = trim(token.substr(0, cm));

        try
        {
            dst = stod(token);
            return true;
        }
        catch (...)
        {
            string clean;
            for (char c : token)
                if (isdigit((unsigned char)c) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E')
                    clean.push_back(c);
            try
            {
                dst = stod(clean);
                return true;
            }
            catch (...)
            {
                cerr << "⚠️ '" << key << "' parse edilemedi: " << token << "\n";
                return false;
            }
        }
    };

    find_double("angle_min", out.angle_min);
    find_double("angle_max", out.angle_max);
    find_double("angle_increment", out.angle_increment);
    find_double("range_min", out.range_min);
    find_double("range_max", out.range_max);

    size_t rpos = content.find("ranges");
    if (rpos == string::npos)
    {
        cerr << "❌ ranges bulunamadi\n";
        return false;
    }
    size_t lb = content.find('[', rpos);
    size_t rb = content.find(']', (lb == string::npos ? rpos : lb));
    if (lb == string::npos || rb == string::npos)
    {
        cerr << "❌ ranges parantezleri bulunamadi\n";
        return false;
    }

    string inner = content.substr(lb + 1, rb - lb - 1);
    for (char &c : inner)
        if (c == '\n' || c == '\r' || c == '\t')
            c = ' ';

    stringstream ss(inner);
    string token;
    out.ranges.clear();

    while (getline(ss, token, ','))
    {
        token = trim(token);
        if (token.empty())
            continue;
        size_t pc = token.find('#');
        if (pc != string::npos)
            token = trim(token.substr(0, pc));

        double val = numeric_limits<double>::quiet_NaN();
        try
        {
            string low = token;
            transform(low.begin(), low.end(), low.begin(), ::tolower);
            if (low == "nan")
                val = numeric_limits<double>::quiet_NaN();
            else
                val = stod(token);
        }
        catch (...)
        { /* NaN kalsın */
        }

        out.ranges.push_back(val);
    }

    cout << " TOML okundu. " << out.ranges.size() << " range degeri.\n";
    return true;
}

/* -------------------- Geometri -------------------- */
static inline Point add(const Point &a, const Point &b) { return {a.x + b.x, a.y + b.y}; }
static inline Point subp(const Point &a, const Point &b) { return {a.x - b.x, a.y - b.y}; }
static inline Point mul(const Point &a, double s) { return {a.x * s, a.y * s}; }
static inline double dotp(const Point &a, const Point &b) { return a.x * b.x + a.y * b.y; }
static inline double crossp(const Point &a, const Point &b) { return a.x * b.y - a.y * b.x; }
static inline double norm(const Point &a) { return std::sqrt(dotp(a, a)); }
static inline Point normalize(const Point &a)
{
    double n = norm(a);
    return (n == 0) ? Point{0, 0} : Point{a.x / n, a.y / n};
}

/* -------------------- Dönüşüm -------------------- */
vector<Point> polar_to_cartesian(const Scan &s)
{
    vector<Point> pts;
    pts.reserve(s.ranges.size());
    for (size_t i = 0; i < s.ranges.size(); ++i)
    {
        double r = s.ranges[i];
        if (std::isnan(r))
            continue;
        if (r < s.range_min || r > s.range_max)
            continue;
        double angle = s.angle_min + double(i) * s.angle_increment; // radyan
        pts.push_back({r * std::cos(angle), r * std::sin(angle)});
    }
    return pts;
}

/* -------------------- PCA tabanlı line fit -------------------- */
Line fit_line_pca(const vector<Point> &pts)
{
    Line L{};
    const size_t n = pts.size();
    double mx = 0, my = 0;
    for (auto &p : pts)
    {
        mx += p.x;
        my += p.y;
    }
    mx /= n;
    my /= n;

    double cxx = 0, cxy = 0, cyy = 0;
    for (auto &p : pts)
    {
        double dx = p.x - mx, dy = p.y - my;
        cxx += dx * dx;
        cxy += dx * dy;
        cyy += dy * dy;
    }
    cxx /= n;
    cxy /= n;
    cyy /= n;

    double tr = cxx + cyy;
    double det = cxx * cyy - cxy * cxy;
    double disc = tr * tr - 4 * det;
    double lambda1 = (tr + (disc > 0 ? std::sqrt(disc) : 0)) / 2.0;

    Point ev;
    if (std::fabs(cxy) > 1e-12)
        ev = {cxy, lambda1 - cxx};
    else
        ev = (cxx >= cyy) ? Point{1, 0} : Point{0, 1};
    ev = normalize(ev);

    L.p = {mx, my};
    L.dir = ev;
    return L;
}

double point_line_distance(const Point &pt, const Line &L)
{
    Point v = subp(pt, L.p);
    double proj = dotp(v, L.dir);
    Point perp = subp(v, mul(L.dir, proj));
    return norm(perp);
}

/* -------------------- RANSAC -------------------- */
vector<Line> ransac_lines(vector<Point> pts, double dist_thresh = 0.02, int min_inliers = 8, int max_iters = 2000)
{
    vector<Line> lines;
    bool sabit_mod = true;

    std::mt19937 rng(sabit_mod
                         ? 42
                         : static_cast<unsigned>(
                               chrono::high_resolution_clock::now().time_since_epoch().count()));

    while ((int)pts.size() >= min_inliers)
    {
        int best_inliers = 0;
        vector<int> best_idx;
        Line best_model{};
        int N = (int)pts.size();

        for (int it = 0; it < max_iters; ++it)
        {
            std::uniform_int_distribution<int> dist(0, N - 1);
            int i = dist(rng), j = dist(rng);
            if (i == j)
                continue;

            Point p1 = pts[i], p2 = pts[j];
            Point dir = subp(p2, p1);
            double nd = norm(dir);
            if (nd < 1e-9)
                continue;
            dir = {dir.x / nd, dir.y / nd};

            Line model{p1, dir};
            vector<int> inliers;
            inliers.reserve(N);
            for (int k = 0; k < N; ++k)
                if (point_line_distance(pts[k], model) <= dist_thresh)
                    inliers.push_back(k);

            if ((int)inliers.size() > best_inliers)
            {
                best_inliers = (int)inliers.size();
                best_idx = std::move(inliers);
                best_model = model;
            }
        }

        if (best_inliers < min_inliers)
            break;

        vector<Point> inlier_pts;
        inlier_pts.reserve(best_idx.size());
        for (int idx : best_idx)
            inlier_pts.push_back(pts[idx]);

        Line refined = fit_line_pca(inlier_pts);
        refined.count = (int)inlier_pts.size();

        // en uzak iki noktayı segment uçları olarak al
        double max_d = 0.0;
        Point a = inlier_pts.front(), b = inlier_pts.front();
        for (size_t i = 0; i < inlier_pts.size(); ++i)
            for (size_t j = i + 1; j < inlier_pts.size(); ++j)
            {
                double dx = inlier_pts[i].x - inlier_pts[j].x;
                double dy = inlier_pts[i].y - inlier_pts[j].y;
                double d = std::sqrt(dx * dx + dy * dy);
                if (d > max_d)
                {
                    max_d = d;
                    a = inlier_pts[i];
                    b = inlier_pts[j];
                }
            }
        refined.p_start = a;
        refined.p_end = b;

        lines.push_back(refined);

        // inlier'ları çıkar
        vector<char> mark(pts.size(), 0);
        for (int idx : best_idx)
            mark[idx] = 1;
        vector<Point> remain;
        remain.reserve(pts.size() - best_idx.size());
        for (size_t k = 0; k < pts.size(); ++k)
            if (!mark[k])
                remain.push_back(pts[k]);
        pts.swap(remain);
    }
    return lines;
}

/* -------------------- Kesişim & açı -------------------- */
bool line_intersection(const Line &l1, const Line &l2, Point &out)
{
    double denom = crossp(l1.dir, l2.dir);
    if (std::fabs(denom) < 1e-9)
        return false;
    Point diff = subp(l2.p, l1.p);
    double t = crossp(diff, l2.dir) / denom;
    out = add(l1.p, mul(l1.dir, t));
    return true;
}

double angle_between_deg(const Line &a, const Line &b)
{
    double na = norm(a.dir), nb = norm(b.dir);
    if (na == 0 || nb == 0)
        return 0.0;
    double cosv = dotp(a.dir, b.dir) / (na * nb);
    cosv = std::clamp(cosv, -1.0, 1.0);
    double ang = std::acos(cosv) * 180.0 / M_PI; // derece
    if (ang > 180)
        ang = 360 - ang;
    return ang;
}

/* -------------------- main -------------------- */
int main()
{
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    cout << "---------------------------------------------\n";
    cout << "   LIDAR VERI ANALIZ PROGRAMI (Etkilesimli)\n";
    cout << "---------------------------------------------\n\n";

    // 1) LIDAR linkleri
    vector<string> urls = {
        "http://abilgisayar.kocaeli.edu.tr/lidar1.toml",
        "http://abilgisayar.kocaeli.edu.tr/lidar2.toml",
        "http://abilgisayar.kocaeli.edu.tr/lidar3.toml",
        "http://abilgisayar.kocaeli.edu.tr/lidar4.toml",
        "http://abilgisayar.kocaeli.edu.tr/lidar5.toml"};

    cout << "Kullanilabilir LIDAR veri setleri:\n";
    for (size_t i = 0; i < urls.size(); ++i)
        cout << "  " << (i + 1) << ") " << urls[i] << "\n";

    cout << "\nBir numara seciniz (1-" << urls.size() << "): " << flush;
    int secim = 0;
    if (!(cin >> secim))
    {
        cerr << "❌ Gecersiz girdi.\n";
        return 1;
    }
    if (secim < 1 || secim > (int)urls.size())
    {
        cerr << "❌ Gecersiz secim!\n";
        return 1;
    }

    string url = urls[secim - 1];
    string temp_file = "temp_lidar.toml";

    // 2) curl ile dosyayı indir

    cout << "\n[INFO] '" << url << "' indiriliyor...\n";
    // Windows ve Linux için güvenli tırnaklama:
    string cmd = "curl -s -L -o \"" + temp_file + "\" \"" + url + "\"";
    int result = system(cmd.c_str());
    if (result != 0)
    {
        cerr << "❌ Dosya indirilemedi (curl hatasi).\n";
        return 1;
    }
    cout << "[OK] Dosya indirildi: " << temp_file << "\n";

    // 🔹 Yerel dosyayı test için kullan
    // temp_file = "scan_data_NaN.toml";
    // cout << "[TEST] Yerel dosya kullaniliyor: " << temp_file << "\n";

    // 3) TOML parse
    Scan s;
    if (!parse_toml(temp_file, s))
    {
        cerr << "[HATA] TOML dosyasi okunamadi.\n";
        return 1;
    }

    // 4) Noktalar
    cout << "[OK] Nokta donusumu...\n";
    auto pts = polar_to_cartesian(s);

    // 5) RANSAC
    double dist_thresh = 0.02;
    int min_inliers = 8;
    int max_iters = 2000;
    cout << "[OK] RANSAC calisiyor...\n";
    auto lines = ransac_lines(pts, dist_thresh, min_inliers, max_iters);
    cout << "[OK] " << lines.size() << " dogru bulundu.\n";

    // 6) Kesisimler (>= 60°)
    double angle_deg_thresh = 60.0;
    vector<Intersection> intersections;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        for (size_t j = i + 1; j < lines.size(); ++j)
        {
            Point ip;
            if (!line_intersection(lines[i], lines[j], ip))
                continue;
            double ang = angle_between_deg(lines[i], lines[j]);
            if (ang >= angle_deg_thresh)
            {
                double dist = std::sqrt(ip.x * ip.x + ip.y * ip.y);
                intersections.push_back(Intersection{ip, (int)i, (int)j, ang, dist});
            }
        }
    }
    cout << "[OK] " << intersections.size() << " kesisim bulundu.\n";

    // 7) Çizim
    cout << " SFML penceresi aciliyor...\n";
    try
    {
        draw_with_sfml(pts, lines, intersections);
        cout << " SFML cizim tamam.\n";
    }
    catch (const std::exception &e)
    {
        cerr << "[SFML HATASI] " << e.what() << "\n";
    }
    catch (...)
    {
        cerr << "[SFML HATASI] Bilinmeyen hata!\n";
    }

#ifdef _WIN32
    system("pause");
#else
    std::cin.get();
#endif
    return 0;
}
