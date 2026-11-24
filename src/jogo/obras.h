// Construção na partida (gameplay/build/build_server.gd do Ventania): cria,
// danifica e destrói peças, faz as sem apoio desabarem (em lotes por passo) e a
// vida das peças novas crescer. As peças das casas da ilha são do mesmo sistema:
// destrutíveis e restauradas a cada partida (ids 0..n_mapa−1, uma por instância
// CAT_PECA do mapa). Cada peça tem colisores no MundoColisao (as do mapa ligam e
// desligam; as dos jogadores entram e saem como dinâmicos), e as paredes do
// térreo abrem e fecham as arestas da navegação dos bots.
#pragma once
#include "conteudo/biblioteca.h"
#include "construcao/construcoes.h"
#include "construcao/dados_construcao.h"
#include "lutador.h"
#include "mundo/mapa.h"
#include "mundo/navegacao.h"

class Obras {
public:
    enum Erro { OK = 0, LONGE, OCUPADO, SEM_APOIO, SEM_MATERIAL, LIMITE, INVALIDO, N_ERROS };
    static const char* mensagem(Erro e);
    // Peças do mapa a partir das instâncias CAT_PECA; `col_ini`/`col_n`: colisores de cada instância.
    bool iniciar(const Pacote& pak, const MapaBrisa* mapa, MundoColisao* mundo, Navegacao* nav, BibliotecaModelos* bib,
                 const u16* col_ini, const u8* col_n, char* erro, int n_erro);
    // Pedido de construção de um lutador (escolha 0..3 = parede, piso, rampa, teto).
    Erro construir(Lutador& l, int material, grade::Slot s, u32 tick);
    Erro pode_construir(const Lutador& l, int material, grade::Slot s) const;  // a prévia (sem gastar)
    // Põe uma peça de `dono` sem conferir alcance nem material (medição do limite e testes).
    Erro colocar(u16 dono, int material, grade::Slot s, bool pronta = false);
    // Dano numa peça (quem: lutador ou nullptr). Picareta numa peça do mapa coleta o material dela.
    bool danificar(int id, f32 quanto, Lutador* quem, bool picareta, u32 tick);
    // Consequências dos eventos de combate de um lutador: tiros e golpes no cenário.
    void processar(Lutador& l, const EventosCombate& ev, u32 tick);
    int peca_do_colisor(int colisor) const;
    void passo(u32 tick);      // obra (a vida cresce) e desabamento em lotes
    void reiniciar();          // partida nova: tira as peças dos jogadores e restaura o mapa
    bool instancia_visivel(int inst) const { return inst < 0 || inst >= 2048 || !(oculta_[inst >> 3] & (1 << (inst & 7))); }
    const Construcoes& estado() const { return estado_; }
    const ConfigConstrucao& config() const { return cfg_; }
    int n_mapa() const { return n_mapa_; }
    // Modelo do kit (parede, piso, rampa, teto × madeira, pedra, metal) no LOD 0..2.
    int modelo(int tipo, int material, int lod) const;
    // Pontos de coleta (árvores e pedras do mapa: harvest_points do Ventania).
    int n_coleta() const { return n_coleta_; }
    Vec3 ponto_coleta(int i) const { return coleta_pos_[i]; }
    f32 raio_coleta(int i) const { return coleta_raio_[i]; }  // meia largura do colisor (xz)
    // Índice do material no inventário (madeira, pedra, metal).
    int tipo_material(int material) const { return tipo_mat_[material < 0 ? 0 : (material > 2 ? 2 : material)]; }
    u32 construidas = 0, destruidas = 0, desabaram = 0, recusadas = 0;
    u32 coleta_props = 0;       // golpes de picareta que coletaram de árvores e pedras
private:
    void destruir(int id, bool desabou);
    void colisores(int id, bool ligar);
    void nav(int id, bool existe);
    Construcoes estado_;
    ConfigConstrucao cfg_;
    const MapaBrisa* mapa_ = nullptr;
    MundoColisao* mundo_ = nullptr;
    Navegacao* nav_ = nullptr;
    BibliotecaModelos* bib_ = nullptr;
    int n_mapa_ = 0;
    int modelos_[4][3][3];      // escolha × material × LOD
    int tipo_mat_[3] = {0, 1, 2};
    i16 peca_col_[MundoColisao::MAX_COLISORES];
    u8 oculta_[256];            // instâncias do mapa destruídas (bits)
    int desabar_[Construcoes::MAX_PECAS];
    int n_desabar_ = 0;
    u8 em_obra_[Construcoes::MAX_PECAS];
    u8 coleta_cat_[256];        // modelo do mapa → 0 nada, 1 madeira (árvore), 2 pedra (rocha)
    static const int MAX_COLETA = 512;
    Vec3 coleta_pos_[MAX_COLETA];
    f32 coleta_raio_[MAX_COLETA];
    int n_coleta_ = 0;
};
