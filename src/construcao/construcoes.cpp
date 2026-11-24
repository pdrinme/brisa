#include "construcoes.h"

#include <string.h>

namespace {
inline u32 misturar(u64 k) {
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    return static_cast<u32>(k);
}
}  // namespace

void Construcoes::Tabela::limpar() {
    for (int i = 0; i < TAM; i++) v[i] = -1;
    usados = apagados = 0;
}

int Construcoes::Tabela::achar(u64 c) const {
    u32 h = misturar(c) & (TAM - 1);
    for (int i = 0; i < TAM; i++, h = (h + 1) & (TAM - 1)) {
        if (v[h] == -1) return -1;
        if (v[h] >= 0 && k[h] == c) return static_cast<int>(h);
    }
    return -1;
}

void Construcoes::Tabela::por(u64 c, i32 valor) {
    int a = achar(c);
    if (a >= 0) { v[a] = valor; return; }
    u32 h = misturar(c) & (TAM - 1);
    for (int i = 0; i < TAM; i++, h = (h + 1) & (TAM - 1))
        if (v[h] < 0) {
            if (v[h] == -2) apagados--;
            k[h] = c;
            v[h] = valor;
            usados++;
            return;
        }
}

void Construcoes::Tabela::apagar(u64 c) {
    int a = achar(c);
    if (a < 0) return;
    v[a] = -2;
    usados--;
    apagados++;
}

void Construcoes::limpar() {
    n_ = dos_jogadores_ = ativas_ = 0;
    slots_.limpar();
    arestas_.limpar();
    for (int i = 0; i < MAX_PECAS; i++) p_[i].ativa = false;
}

void Construcoes::ligar_arestas(int id) {
    u64 a[4];
    grade::arestas(p_[id].tipo, p_[id].cel, p_[id].rot, a);
    for (int k = 0; k < 4; k++) {
        int no = id * 4 + k, pos = arestas_.achar(a[k]);
        chave_no_[no] = a[k];
        prox_no_[no] = pos >= 0 ? arestas_.v[pos] : -1;
        arestas_.por(a[k], no);
    }
}

void Construcoes::desligar_arestas(int id) {
    for (int k = 0; k < 4; k++) {
        int no = id * 4 + k, pos = arestas_.achar(chave_no_[no]);
        if (pos < 0) continue;
        if (arestas_.v[pos] == no) {
            if (prox_no_[no] >= 0) arestas_.v[pos] = prox_no_[no];
            else arestas_.apagar(chave_no_[no]);
            continue;
        }
        for (int q = arestas_.v[pos]; q >= 0; q = prox_no_[q])
            if (prox_no_[q] == no) { prox_no_[q] = prox_no_[no]; break; }
    }
}

// Muitos apagados deixam a busca lenta: refaz as tabelas a partir das peças ativas.
void Construcoes::reconstruir() {
    slots_.limpar();
    arestas_.limpar();
    for (int id = 0; id < n_; id++)
        if (p_[id].ativa) {
            slots_.por(grade::chave(p_[id].tipo, p_[id].cel), id);
            ligar_arestas(id);
        }
}

int Construcoes::adicionar(const Peca& p, int id, int primeiro) {
    if (id < 0) {
        for (int i = primeiro; i < MAX_PECAS; i++)
            if (!p_[i].ativa) { id = i; break; }
        if (id < 0) return -1;
    }
    if (id >= MAX_PECAS || p_[id].ativa) return -1;
    p_[id] = p;
    p_[id].ativa = true;
    if (id >= n_) n_ = id + 1;
    if (p.dono) dos_jogadores_++;
    ativas_++;
    if (slots_.apagados > Tabela::TAM / 4 || arestas_.apagados > Tabela::TAM / 4) reconstruir();
    slots_.por(grade::chave(p.tipo, p.cel), id);
    ligar_arestas(id);
    return id;
}

void Construcoes::remover(int id) {
    if (id < 0 || id >= n_ || !p_[id].ativa) return;
    desligar_arestas(id);
    slots_.apagar(grade::chave(p_[id].tipo, p_[id].cel));
    p_[id].ativa = false;
    if (p_[id].dono) dos_jogadores_--;
    ativas_--;
}

int Construcoes::no_slot(int tipo, grade::Celula c) const {
    int pos = slots_.achar(grade::chave(tipo, c));
    return pos >= 0 ? slots_.v[pos] : -1;
}

int Construcoes::vizinhos(int id, int* s, int max) const {
    int n = 0;
    u64 a[4];
    grade::arestas(p_[id].tipo, p_[id].cel, p_[id].rot, a);
    for (int k = 0; k < 4; k++) {
        int pos = arestas_.achar(a[k]);
        if (pos < 0) continue;
        for (int q = arestas_.v[pos]; q >= 0; q = prox_no_[q]) {
            int o = q / 4;
            if (o == id) continue;
            bool tem = false;
            for (int j = 0; j < n; j++) tem = tem || s[j] == o;
            if (!tem && n < max) s[n++] = o;
        }
    }
    return n;
}

bool Construcoes::teria_apoio(int tipo, grade::Celula c, int rot, bool ancorada) const {
    if (ancorada) return true;
    u64 a[4];
    grade::arestas(tipo, c, rot, a);
    for (int k = 0; k < 4; k++)
        if (arestas_.achar(a[k]) >= 0) return true;
    return false;
}

int Construcoes::sem_apoio(const int* viz, int nv, int* saida, int max) {
    static int fila[MAX_PECAS], visitadas[MAX_PECAS];
    int ns = 0;
    busca_++;
    u32 fim_busca = busca_;
    memset(segura_, 0, sizeof segura_);  // 0 ?, 1 segura, 2 condenada
    for (int s = 0; s < nv; s++) {
        int ini = viz[s];
        if (ini < 0 || ini >= n_ || !p_[ini].ativa || segura_[ini]) continue;
        busca_++;
        int cab = 0, fim = 0, nvis = 0;
        fila[fim++] = ini;
        marca_[ini] = busca_;
        visitadas[nvis++] = ini;
        bool achou = false;
        while (cab < fim && !achou) {
            int id = fila[cab++];
            if (p_[id].ancorada || segura_[id] == 1) { achou = true; break; }
            int vz[64];
            int k = vizinhos(id, vz, 64);
            for (int j = 0; j < k; j++) {
                int v = vz[j];
                if (marca_[v] == busca_) continue;
                marca_[v] = busca_;
                fila[fim++] = v;
                visitadas[nvis++] = v;
            }
        }
        for (int j = 0; j < nvis; j++) {
            int id = visitadas[j];
            if (achou) segura_[id] = 1;
            else if (segura_[id] != 2) {
                segura_[id] = 2;
                if (ns < max) saida[ns++] = id;
            }
        }
    }
    (void)fim_busca;
    return ns;
}
