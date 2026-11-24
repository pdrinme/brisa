// Estado das construções (gameplay/build/construcoes.gd do Ventania): as peças
// do mapa (ids 0..n_mapa−1, fixos) e as dos jogadores, com os índices por slot
// e por aresta da grade. Uma peça nova precisa estar ancorada ou tocar outra;
// depois de remover peças, as que ficaram sem caminho até uma ancorada desabam
// (busca em largura que para cedo ao achar uma âncora).
#pragma once
#include "grade.h"

struct Peca {
    static const int MAX_COLISORES = 9;   // parede com aberturas: uma caixa por ladrilho
    bool ativa = false, ancorada = false;
    u8 tipo = 0, rot = 0, material = 0;
    u16 mascara = 511, dono = 0;          // dono 0 = peça do mapa
    grade::Celula cel;
    f32 vida = 0, vida_max = 1, obra = 0; // obra: 1 = começando, 0 = pronta
    i16 instancia = -1;                   // instância do mapa (peças do mapa)
    u8 n_col = 0;
    u16 col[MAX_COLISORES];
    f32 dano_frac() const { f32 f = 1.0f - vida / (vida_max > 1 ? vida_max : 1); return f < 0 ? 0 : (f > 1 ? 1 : f); }
};

class Construcoes {
public:
    static const int MAX_PECAS = 1024;
    void limpar();
    int n() const { return n_; }                       // ids usados (inclui inativas)
    const Peca& peca(int id) const { return p_[id]; }
    Peca& peca_mut(int id) { return p_[id]; }
    // Põe a peça no id dado (id < 0: o primeiro livre a partir de `primeiro_livre`). Devolve o id ou −1.
    int adicionar(const Peca& p, int id = -1, int primeiro_livre = 0);
    void remover(int id);
    int no_slot(int tipo, grade::Celula c) const;      // id ou −1
    int vizinhos(int id, int* saida, int max) const;   // peças que dividem aresta
    bool teria_apoio(int tipo, grade::Celula c, int rot, bool ancorada) const;
    // Das peças `vizinhos`, as que ficaram sem caminho até uma ancorada.
    int sem_apoio(const int* vizinhos, int n, int* saida, int max);
    int dos_jogadores() const { return dos_jogadores_; }
    int ativas() const { return ativas_; }
private:
    struct Tabela {  // endereçamento aberto u64 → i32 (−1 vazio, −2 apagado)
        static const int TAM = 8192;
        u64 k[TAM];
        i32 v[TAM];
        int usados = 0, apagados = 0;
        void limpar();
        int achar(u64 chave) const;          // posição ou −1
        void por(u64 chave, i32 valor);
        void apagar(u64 chave);
    };
    void ligar_arestas(int id);
    void desligar_arestas(int id);
    void reconstruir();
    Peca p_[MAX_PECAS];
    int n_ = 0, dos_jogadores_ = 0, ativas_ = 0;
    Tabela slots_, arestas_;                // aresta → primeiro nó (id·4 + k)
    i32 prox_no_[MAX_PECAS * 4];            // lista de peças por aresta
    u64 chave_no_[MAX_PECAS * 4];
    u32 marca_[MAX_PECAS];
    u32 busca_ = 0;
    u8 segura_[MAX_PECAS];
};
