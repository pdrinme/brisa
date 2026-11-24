#include "grade.h"

#include <math.h>
#include <string.h>

namespace grade {
namespace {
inline int piso_div(f32 v) { return static_cast<int>(floorf(v / T)); }
inline u64 vert(int x, int y, int z) {
    return (static_cast<u64>(x + 512) << 20) | (static_cast<u64>(y + 512) << 10) | static_cast<u64>(z + 512);
}
inline u64 aresta(u64 a, u64 b) { return ((a < b ? a : b) << 30) | (a < b ? b : a); }
}  // namespace

int tipo_do_slot(int escolha, int rot) {
    switch (escolha) {
    case ESC_PAREDE: return rot % 2 == 0 ? PAREDE_X : PAREDE_Z;
    case ESC_PISO: return PISO;
    case ESC_RAMPA: return RAMPA;
    default: return TETO;
    }
}

int escolha_de(int tipo) {
    switch (tipo) {
    case PAREDE_X:
    case PAREDE_Z: return ESC_PAREDE;
    case PISO: return ESC_PISO;
    case RAMPA: return ESC_RAMPA;
    default: return ESC_TETO;
    }
}

const char* nome_escolha(int e) {
    static const char* const N[N_ESCOLHAS] = {"parede", "piso", "rampa", "teto"};
    return e >= 0 && e < N_ESCOLHAS ? N[e] : "?";
}

u64 chave(int tipo, Celula c) {
    return (static_cast<u64>(tipo) << 40) | vert(c.x, c.y, c.z);
}

void transformacao(int tipo, Celula c, int rot, Vec3* pos, f32* yaw) {
    f32 x = c.x * T, y = c.y * T, z = c.z * T;
    switch (tipo) {
    case PAREDE_X: *pos = Vec3(x + 2, y, z); *yaw = rot == 2 ? 180.0f : 0.0f; break;
    case PAREDE_Z: *pos = Vec3(x, y, z + 2); *yaw = rot == 1 ? 90.0f : -90.0f; break;
    default: *pos = Vec3(x + 2, y, z + 2); *yaw = (rot % 4) * 90.0f; break;
    }
}

Celula celula_da_posicao(int tipo, Vec3 p) {
    Celula c;
    c.y = static_cast<int>(floorf(p.y / T + 0.5f));
    switch (tipo) {
    case PAREDE_X: c.x = piso_div(p.x - 2 + 0.01f); c.z = static_cast<int>(floorf(p.z / T + 0.5f)); break;
    case PAREDE_Z: c.x = static_cast<int>(floorf(p.x / T + 0.5f)); c.z = piso_div(p.z - 2 + 0.01f); break;
    default: c.x = piso_div(p.x - 2 + 0.01f); c.z = piso_div(p.z - 2 + 0.01f); break;
    }
    return c;
}

Vec3 centro(int tipo, Celula c) {
    Vec3 b(c.x * T, c.y * T, c.z * T);
    switch (tipo) {
    case PAREDE_X: return b + Vec3(2, 2, 0);
    case PAREDE_Z: return b + Vec3(0, 2, 2);
    case RAMPA: return b + Vec3(2, 2, 2);
    case TETO: return b + Vec3(2, 0.8f, 2);
    default: return b + Vec3(2, 0, 2);
    }
}

void arestas(int tipo, Celula c, int rot, u64 s[4]) {
    int x = c.x, y = c.y, z = c.z;
    switch (tipo) {
    case PISO:
    case TETO:
        s[0] = aresta(vert(x, y, z), vert(x + 1, y, z));
        s[1] = aresta(vert(x + 1, y, z), vert(x + 1, y, z + 1));
        s[2] = aresta(vert(x, y, z + 1), vert(x + 1, y, z + 1));
        s[3] = aresta(vert(x, y, z), vert(x, y, z + 1));
        break;
    case PAREDE_X:
        s[0] = aresta(vert(x, y, z), vert(x + 1, y, z));
        s[1] = aresta(vert(x, y + 1, z), vert(x + 1, y + 1, z));
        s[2] = aresta(vert(x, y, z), vert(x, y + 1, z));
        s[3] = aresta(vert(x + 1, y, z), vert(x + 1, y + 1, z));
        break;
    case PAREDE_Z:
        s[0] = aresta(vert(x, y, z), vert(x, y, z + 1));
        s[1] = aresta(vert(x, y + 1, z), vert(x, y + 1, z + 1));
        s[2] = aresta(vert(x, y, z), vert(x, y + 1, z));
        s[3] = aresta(vert(x, y, z + 1), vert(x, y + 1, z + 1));
        break;
    default: {  // RAMPA: aresta de baixo (lado oposto à subida), de cima (lado da subida) e as laterais
        int b[2][3], t[2][3];
        switch (rot % 4) {
        case 0: { int bb[2][3] = {{x, y, z + 1}, {x + 1, y, z + 1}}, tt[2][3] = {{x, y + 1, z}, {x + 1, y + 1, z}};
                  memcpy(b, bb, sizeof b); memcpy(t, tt, sizeof t); break; }
        case 1: { int bb[2][3] = {{x + 1, y, z}, {x + 1, y, z + 1}}, tt[2][3] = {{x, y + 1, z}, {x, y + 1, z + 1}};
                  memcpy(b, bb, sizeof b); memcpy(t, tt, sizeof t); break; }
        case 2: { int bb[2][3] = {{x, y, z}, {x + 1, y, z}}, tt[2][3] = {{x, y + 1, z + 1}, {x + 1, y + 1, z + 1}};
                  memcpy(b, bb, sizeof b); memcpy(t, tt, sizeof t); break; }
        default: { int bb[2][3] = {{x, y, z}, {x, y, z + 1}}, tt[2][3] = {{x + 1, y + 1, z}, {x + 1, y + 1, z + 1}};
                   memcpy(b, bb, sizeof b); memcpy(t, tt, sizeof t); break; }
        }
        u64 vb0 = vert(b[0][0], b[0][1], b[0][2]), vb1 = vert(b[1][0], b[1][1], b[1][2]);
        u64 vt0 = vert(t[0][0], t[0][1], t[0][2]), vt1 = vert(t[1][0], t[1][1], t[1][2]);
        s[0] = aresta(vb0, vb1);
        s[1] = aresta(vt0, vt1);
        s[2] = aresta(vb0, vt0);
        s[3] = aresta(vb1, vt1);
        break;
    }
    }
}

bool ancorada(int tipo, Celula c, int rot, const Relevo* r) {
    if (!r) return c.y <= 0;
    Vec3 b(c.x * T, c.y * T, c.z * T);
    Vec3 pts[5];
    int n = 0;
    switch (tipo) {
    case PAREDE_X: pts[n++] = b; pts[n++] = b + Vec3(T, 0, 0); pts[n++] = b + Vec3(2, 0, 0); break;
    case PAREDE_Z: pts[n++] = b; pts[n++] = b + Vec3(0, 0, T); pts[n++] = b + Vec3(0, 0, 2); break;
    case RAMPA:
        switch (rot % 4) {
        case 0: pts[n++] = b + Vec3(0, 0, T); pts[n++] = b + Vec3(T, 0, T); break;
        case 1: pts[n++] = b + Vec3(T, 0, 0); pts[n++] = b + Vec3(T, 0, T); break;
        case 2: pts[n++] = b; pts[n++] = b + Vec3(T, 0, 0); break;
        default: pts[n++] = b; pts[n++] = b + Vec3(0, 0, T); break;
        }
        break;
    default:
        pts[n++] = b; pts[n++] = b + Vec3(T, 0, 0); pts[n++] = b + Vec3(0, 0, T); pts[n++] = b + Vec3(T, 0, T); pts[n++] = b + Vec3(2, 0, 2);
        break;
    }
    for (int i = 0; i < n; i++)
        if (r->altura(pts[i].x, pts[i].z) >= pts[i].y - 0.35f) return true;
    return false;
}

Slot alvo(int escolha, Vec3 pes, f32 yaw, f32 pitch) {
    Celula base;
    base.x = piso_div(pes.x);
    base.y = static_cast<int>(floorf((pes.y + 0.3f) / T));
    base.z = piso_div(pes.z);
    // direção cardinal do olhar: 0 = −Z, 1 = −X, 2 = +Z, 3 = +X
    int d = static_cast<int>(floorf(yaw / (3.14159265f * 0.5f) + 0.5f));
    d = ((d % 4) + 4) % 4;
    static const int P[4][3] = {{0, 0, -1}, {-1, 0, 0}, {0, 0, 1}, {1, 0, 0}};
    int cima = pitch > 38.0f * 3.14159265f / 180.0f ? 1 : 0;
    Slot s;
    switch (escolha) {
    case ESC_PAREDE: {
        Celula c = base;
        c.y += cima;
        switch (d) {
        case 0: s.tipo = PAREDE_X; s.cel = c; s.rot = 0; break;
        case 2: s.tipo = PAREDE_X; s.cel = c; s.cel.z += 1; s.rot = 2; break;
        case 1: s.tipo = PAREDE_Z; s.cel = c; s.rot = 1; break;
        default: s.tipo = PAREDE_Z; s.cel = c; s.cel.x += 1; s.rot = 3; break;
        }
        return s;
    }
    case ESC_PISO:
        s.tipo = PISO;
        s.rot = 0;
        s.cel = base;
        if (pitch >= -35.0f * 3.14159265f / 180.0f) { s.cel.x += P[d][0]; s.cel.z += P[d][2]; s.cel.y += cima; }
        return s;
    case ESC_RAMPA:
        s.tipo = RAMPA;
        s.rot = d;
        s.cel = base;
        s.cel.x += P[d][0]; s.cel.z += P[d][2]; s.cel.y += cima;
        return s;
    default:
        s.tipo = TETO;
        s.rot = 0;
        s.cel = base;
        s.cel.y += 1;
        return s;
    }
}
}  // namespace grade
