#ifndef NET_MINECRAFT_WORLD_LEVEL_LIGHTING__LightEngine_H__
#define NET_MINECRAFT_WORLD_LEVEL_LIGHTING__LightEngine_H__

// 增量 BFS 光照引擎（天空光 / 方块光各一个实例）。
//
// 处理顺序固定为：待检查方块 -> 减光队列 -> 增光队列。
// 只有减光全部做完才会增光，避免“互相照亮”的残影。
//
// World 需要提供：
//   bool loaded(int64_t x, int64_t z);
//   int  get(int64_t x, int y, int64_t z);            // 当前光照值
//   void set(int64_t x, int y, int64_t z, int v);
//   int  attenuation(int64_t x, int y, int64_t z);    // 光进入该格的衰减，>= 1
//   int  emission(int64_t x, int y, int64_t z);       // 该格自身光源（天空层：露天为 15）

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>

class LightEngine
{
public:
    static const int HEIGHT = 128;

    // 请求重新检查一个盒子（含两端）。盒子是惰性展开的，几乎不占内存。
    void checkBox(int64_t x0, int y0, int64_t z0, int64_t x1, int y1, int64_t z1) {
        if (x0 > x1) std::swap(x0, x1);
        if (y0 > y1) std::swap(y0, y1);
        if (z0 > z1) std::swap(z0, z1);
        if (y0 < 0) y0 = 0;
        if (y1 >= HEIGHT) y1 = HEIGHT - 1;
        if (y0 > y1) return;
        if (!_boxes.empty()) {
            const Box& b = _boxes.back();
            // 尚未开始处理且已被上一个盒子覆盖的请求直接丢弃
            if (b.cx == b.x0 && b.cy == b.y0 && b.cz == b.z0 &&
                x0 >= b.x0 && x1 <= b.x1 && y0 >= b.y0 && y1 <= b.y1 && z0 >= b.z0 && z1 <= b.z1) return;
        }
        Box b = { x0, x1, z0, z1, y0, y1, x0, z0, y0 };
        _boxes.push_back(b);
    }

    bool hasWork() const { return !_boxes.empty() || !_dec.empty() || !_inc.empty(); }
    int pending() const { return (int)(_boxes.size() + _dec.size() + _inc.size()); }
    void clear() { _boxes.clear(); _dec.clear(); _inc.clear(); }

    // 处理至多 budget 个节点，返回剩余预算。onChange(x, y, z) 在光照值改变时回调。
    template <class World, class OnChange>
    int process(World& w, int budget, OnChange onChange) {
        while (budget > 0 && !_boxes.empty()) {
            Box& b = _boxes.front();
            const int64_t x = b.cx, z = b.cz;
            const int y = b.cy;
            bool done = false;
            if (++b.cy > b.y1) {
                b.cy = b.y0;
                if (++b.cz > b.z1) {
                    b.cz = b.z0;
                    if (++b.cx > b.x1) done = true;
                }
            }
            if (done) _boxes.pop_front();
            --budget;
            check(w, x, y, z, onChange);
        }
        while (budget > 0 && _boxes.empty() && !_dec.empty()) {
            const Node n = _dec.front();
            _dec.pop_front();
            --budget;
            for (int d = 0; d < 6; ++d) {
                const int64_t x = n.x + DX(d), z = n.z + DZ(d);
                const int y = n.y + DY(d);
                if (y < 0 || y >= HEIGHT || !w.loaded(x, z)) continue;
                const int v = w.get(x, y, z);
                if (v == 0) continue;
                if (v < n.level) {
                    // 可能由被移除的光供给：先清掉，之后由边界重新扩散
                    const int e = w.emission(x, y, z);
                    w.set(x, y, z, e);
                    if (e != v) onChange(x, y, z);
                    _dec.push_back(Node(x, y, z, v));
                    if (e > 0) _inc.push_back(Node(x, y, z, e));
                } else {
                    _inc.push_back(Node(x, y, z, v));
                }
            }
        }
        while (budget > 0 && _boxes.empty() && _dec.empty() && !_inc.empty()) {
            const Node n = _inc.front();
            _inc.pop_front();
            --budget;
            if (!w.loaded(n.x, n.z)) continue;
            const int level = w.get(n.x, n.y, n.z);
            if (level <= 1) continue;
            for (int d = 0; d < 6; ++d) {
                const int64_t x = n.x + DX(d), z = n.z + DZ(d);
                const int y = n.y + DY(d);
                if (y < 0 || y >= HEIGHT || !w.loaded(x, z)) continue;
                const int v = w.get(x, y, z);
                if (v >= level - 1) continue;          // 快速排除
                const int t = level - w.attenuation(x, y, z);
                if (t > v) {
                    w.set(x, y, z, t);
                    onChange(x, y, z);
                    _inc.push_back(Node(x, y, z, t));
                }
            }
        }
        return budget;
    }

private:
    struct Box { int64_t x0, x1, z0, z1; int y0, y1; int64_t cx, cz; int cy; };
    struct Node {
        int64_t x, z; int16_t y; uint8_t level;
        Node(int64_t x_, int y_, int64_t z_, int l) : x(x_), z(z_), y((int16_t)y_), level((uint8_t)l) {}
    };
    static int DX(int d) { return d == 0 ? -1 : d == 1 ? 1 : 0; }
    static int DY(int d) { return d == 2 ? -1 : d == 3 ? 1 : 0; }
    static int DZ(int d) { return d == 4 ? -1 : d == 5 ? 1 : 0; }

    template <class World, class OnChange>
    void check(World& w, int64_t x, int y, int64_t z, OnChange& onChange) {
        if (!w.loaded(x, z)) return;
        const int old = w.get(x, y, z);
        const int emit = w.emission(x, y, z);
        if (emit >= 15 && old == 15) return;   // 露天格已是满值：最常见的情况
        int best = 0;
        for (int d = 0; d < 6; ++d) {
            const int64_t nx = x + DX(d), nz = z + DZ(d);
            const int ny = y + DY(d);
            if (ny < 0 || ny >= HEIGHT || !w.loaded(nx, nz)) continue;
            const int v = w.get(nx, ny, nz);
            if (v > best) best = v;
        }
        const int expected = std::max(emit, best - w.attenuation(x, y, z));
        if (expected > old) {
            w.set(x, y, z, expected);
            onChange(x, y, z);
            _inc.push_back(Node(x, y, z, expected));
        } else if (expected < old) {
            w.set(x, y, z, emit);
            onChange(x, y, z);
            _dec.push_back(Node(x, y, z, old));
            if (emit > 0) _inc.push_back(Node(x, y, z, emit));
        }
    }

    std::deque<Box> _boxes;
    std::deque<Node> _dec, _inc;
};

#endif
