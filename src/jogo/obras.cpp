#include "obras.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {
const char* const MATERIAIS[3] = {"madeira", "pedra", "metal"};
i16 g_inst_do_col[MundoColisao::MAX_COLISORES];  // colisor estático → instância do mapa
}  // namespace

const char* Obras::mensagem(Erro e) {
    switch (e) {
    case OK: return "";
    case LONGE: return "LONGE DEMAIS";
    case OCUPADO: return "JÁ TEM UMA PEÇA AQUI";
    case SEM_APOIO: return "SEM APOIO";
    case SEM_MATERIAL: return "MATERIAL INSUFICIENTE";
    case LIMITE: return "LIMITE DE PEÇAS";
    default: return "NÃO DÁ PARA CONSTRUIR AQUI";
    }
}

bool Obras::iniciar(const Pacote& pak, const MapaBrisa* mapa, MundoColisao* mundo, Navegacao* nav, BibliotecaModelos* bib,
                    const u16* col_ini, const u8* col_n, char* erro, int ne) {
    mapa_ = mapa;
    mundo_ = mundo;
    nav_ = nav;
    bib_ = bib;
    u32 t = 0;
    char e[96];
    const u8* d = pak.arquivo("dados/construcao.bdat", &t);
    if (!d || !cfg_.carregar(d, t, e, sizeof e)) { snprintf(erro, ne, "construção: %s", d ? e : "dados/construcao.bdat ausente"); return false; }
    // Modelos do kit: escolha × material × LOD (o que não tem LOD usa o anterior).
    for (int esc = 0; esc < 4; esc++)
        for (int m = 0; m < 3; m++)
            for (int lod = 0; lod < 3; lod++) {
                char nome[48];
                if (lod == 0) snprintf(nome, sizeof nome, "%s_%s", grade::nome_escolha(esc), MATERIAIS[m]);
                else snprintf(nome, sizeof nome, "%s_%s_lod%d", grade::nome_escolha(esc), MATERIAIS[m], lod);
                char arq[64];
                snprintf(arq, sizeof arq, "modelos/%s.bmod", nome);
                int k = pak.arquivo(arq, &t) ? bib->carregar(nome, erro, ne) : -1;
                if (k < 0 && lod == 0) return false;
                modelos_[esc][m][lod] = k >= 0 ? k : modelos_[esc][m][lod - 1];
            }
    // Materiais no inventário pelo id (itens.json).
    for (int m = 0; m < 3; m++) tipo_mat_[m] = m;
    // Coleta: árvores dão madeira, rochas dão pedra (harvest_points do Ventania).
    memset(coleta_cat_, 0, sizeof coleta_cat_);
    for (int i = 0; i < mapa->n_modelos() && i < 256; i++) {
        const char* n = mapa->modelo(i).nome;
        if (!strcmp(n, "pinheiro_01") || !strcmp(n, "arvore_redonda_01")) coleta_cat_[i] = 1;
        else if (!strcmp(n, "pedra_01")) coleta_cat_[i] = 2;
    }
    // Colisor → instância (coleta e peças do mapa) e as peças do mapa.
    for (int i = 0; i < MundoColisao::MAX_COLISORES; i++) { g_inst_do_col[i] = -1; peca_col_[i] = -1; }
    estado_.limpar();
    n_mapa_ = 0;
    for (int i = 0; i < mapa->n_instancias(); i++) {
        for (int k = 0; k < col_n[i]; k++) g_inst_do_col[col_ini[i] + k] = static_cast<i16>(i);
        const InstanciaMapa& in = mapa->instancia(i);
        if (in.categoria != CAT_PECA || !in.eh_peca()) continue;
        Peca p;
        p.tipo = static_cast<u8>(in.peca_tipo());
        p.rot = static_cast<u8>(in.peca_rot());
        p.material = static_cast<u8>(in.peca_material());
        p.mascara = static_cast<u16>(in.peca_mascara());
        p.cel = grade::celula_da_posicao(p.tipo, Vec3(in.x, in.y, in.z));
        p.dono = 0;
        p.vida = p.vida_max = cfg_.materiais[p.material].vida_max;
        p.obra = 0;
        p.instancia = static_cast<i16>(i);
        p.ancorada = grade::ancorada(p.tipo, p.cel, p.rot, &mapa->relevo());
        p.n_col = static_cast<u8>(col_n[i] < Peca::MAX_COLISORES ? col_n[i] : Peca::MAX_COLISORES);
        for (int k = 0; k < p.n_col; k++) p.col[k] = static_cast<u16>(col_ini[i] + k);
        int id = estado_.adicionar(p, n_mapa_);
        if (id < 0) { snprintf(erro, ne, "construção: peças do mapa demais"); return false; }
        for (int k = 0; k < p.n_col; k++) peca_col_[p.col[k]] = static_cast<i16>(id);
        n_mapa_++;
    }
    n_coleta_ = 0;
    for (int i = 0; i < mapa->n_instancias() && n_coleta_ < MAX_COLETA; i++) {
        const InstanciaMapa& in = mapa->instancia(i);
        if (in.modelo >= 256 || !coleta_cat_[in.modelo]) continue;
        f32 r = 0.3f;  // meia largura do colisor no plano (chega perto o bastante para a picareta)
        for (int k = 0; k < col_n[i]; k++) {
            const Colisor& cl = mundo->colisor(col_ini[i] + k);
            r = fmaxf(r, fmaxf(fmaxf(cl.wmax_x - in.x, in.x - cl.wmin_x), fmaxf(cl.wmax_z - in.z, in.z - cl.wmin_z)));
        }
        coleta_raio_[n_coleta_] = r;
        coleta_pos_[n_coleta_++] = Vec3(in.x, in.y, in.z);
    }
    memset(oculta_, 0, sizeof oculta_);
    memset(em_obra_, 0, sizeof em_obra_);
    n_desabar_ = 0;
    construidas = destruidas = desabaram = recusadas = coleta_props = 0;
    return true;
}

int Obras::modelo(int tipo, int material, int lod) const {
    int esc = grade::escolha_de(tipo);
    material = material < 0 ? 0 : (material > 2 ? 2 : material);
    lod = lod < 0 ? 0 : (lod > 2 ? 2 : lod);
    return modelos_[esc][material][lod];
}

int Obras::peca_do_colisor(int c) const { return c >= 0 && c < MundoColisao::MAX_COLISORES ? peca_col_[c] : -1; }

Obras::Erro Obras::pode_construir(const Lutador& l, int material, grade::Slot s) const {
    if (!l.vivo || material < 0 || material > 2 || s.tipo < 0 || s.tipo > grade::TETO) return INVALIDO;
    Vec3 c = grade::centro(s.tipo, s.cel), d = c - l.p.pos;
    if (sqrtf(ponto(d, d)) > cfg_.alcance) return LONGE;
    if (estado_.no_slot(s.tipo, s.cel) >= 0) return OCUPADO;
    if (estado_.dos_jogadores() >= cfg_.limite_pecas) return LIMITE;
    if (l.comb.inv.materiais[tipo_material(material)] < cfg_.custo) return SEM_MATERIAL;
    bool anc = grade::ancorada(s.tipo, s.cel, s.rot, mapa_ ? &mapa_->relevo() : nullptr);
    if (!estado_.teria_apoio(s.tipo, s.cel, s.rot, anc)) return SEM_APOIO;
    return OK;
}

Obras::Erro Obras::construir(Lutador& l, int material, grade::Slot s, u32 tick) {
    Erro e = pode_construir(l, material, s);
    if (e != OK) { recusadas++; return e; }
    e = colocar(l.id, material, s);
    if (e != OK) return e;
    l.comb.inv.materiais[tipo_material(material)] = static_cast<u16>(l.comb.inv.materiais[tipo_material(material)] - cfg_.custo);
    l.stats.construcoes++;
    (void)tick;
    return OK;
}

Obras::Erro Obras::colocar(u16 dono, int material, grade::Slot s, bool pronta) {
    if (material < 0 || material > 2 || s.tipo < 0 || s.tipo > grade::TETO) return INVALIDO;
    if (estado_.no_slot(s.tipo, s.cel) >= 0) return OCUPADO;
    if (estado_.dos_jogadores() >= cfg_.limite_pecas) return LIMITE;
    if (!estado_.teria_apoio(s.tipo, s.cel, s.rot, grade::ancorada(s.tipo, s.cel, s.rot, mapa_ ? &mapa_->relevo() : nullptr)))
        return SEM_APOIO;
    Peca p;
    p.tipo = static_cast<u8>(s.tipo);
    p.rot = static_cast<u8>(s.rot);
    p.material = static_cast<u8>(material);
    p.mascara = 511;
    p.cel = s.cel;
    p.dono = dono;
    p.vida_max = cfg_.materiais[material].vida_max;
    p.vida = pronta ? p.vida_max : p.vida_max * cfg_.materiais[material].vida_inicial;
    p.obra = pronta ? 0 : 1;
    p.ancorada = grade::ancorada(s.tipo, s.cel, s.rot, mapa_ ? &mapa_->relevo() : nullptr);
    // colisão do kit (dinâmica)
    Vec3 pos;
    f32 yaw;
    grade::transformacao(s.tipo, s.cel, s.rot, &pos, &yaw);
    int cols[Peca::MAX_COLISORES];
    int nc = mundo_ ? mundo_->adicionar_dinamico((*bib_)[modelo(s.tipo, material, 0)], pos, yaw, cols, Peca::MAX_COLISORES) : 0;
    p.n_col = static_cast<u8>(nc);
    for (int k = 0; k < nc; k++) p.col[k] = static_cast<u16>(cols[k]);
    int id = estado_.adicionar(p, -1, n_mapa_);
    if (id < 0) {
        for (int k = 0; k < nc; k++) mundo_->remover_dinamico(cols[k]);
        recusadas++;
        return LIMITE;
    }
    for (int k = 0; k < nc; k++) peca_col_[cols[k]] = static_cast<i16>(id);
    em_obra_[id] = pronta ? 0 : 1;
    nav(id, true);
    construidas++;
    return OK;
}

void Obras::colisores(int id, bool ligar) {
    Peca& p = estado_.peca_mut(id);
    for (int k = 0; k < p.n_col; k++) {
        if (p.dono == 0) mundo_->ativar(p.col[k], ligar);
        else if (!ligar) {
            mundo_->remover_dinamico(p.col[k]);
            peca_col_[p.col[k]] = -1;
        }
    }
}

void Obras::nav(int id, bool existe) {
    const Peca& p = estado_.peca(id);
    if (!nav_ || (p.tipo != grade::PAREDE_X && p.tipo != grade::PAREDE_Z)) return;
    // parede com porta (máscara sem os ladrilhos 1 e 4, como o grade.gd do Ventania): passa
    bool porta = (p.mascara & ((1 << 1) | (1 << 4))) == 0;
    nav_->parede(p.tipo == grade::PAREDE_X ? 0 : 1, p.cel.x, p.cel.y, p.cel.z, existe, porta);
}

bool Obras::danificar(int id, f32 quanto, Lutador* quem, bool picareta, u32 tick) {
    if (id < 0 || id >= estado_.n() || !estado_.peca(id).ativa || quanto <= 0) return false;
    Peca& p = estado_.peca_mut(id);
    Inventario* inv = quem ? &quem->comb.inv : nullptr;
    // picareta numa peça do mapa: coleta o material dela
    if (picareta && inv && p.dono == 0) {
        int n = inv->por_material(tipo_material(p.material), cfg_.coleta_peca_mapa);
        quem->stats.coleta += n;
    }
    p.vida -= quanto;
    if (p.vida <= 0) {
        if (picareta && inv && p.dono == 0) {
            int n = inv->por_material(tipo_material(p.material), cfg_.bonus_destruir);
            quem->stats.coleta += n;
        }
        destruir(id, false);
        return true;
    }
    (void)tick;
    return false;
}

void Obras::destruir(int id, bool desabou) {
    int viz[64];
    int nv = estado_.vizinhos(id, viz, 64);
    const Peca& p = estado_.peca(id);
    if (!p.ativa) return;
    colisores(id, false);
    nav(id, false);
    if (p.dono == 0 && p.instancia >= 0 && p.instancia < 2048) oculta_[p.instancia >> 3] |= static_cast<u8>(1 << (p.instancia & 7));
    em_obra_[id] = 0;
    estado_.remover(id);
    if (desabou) desabaram++;
    else destruidas++;
    int cond[Construcoes::MAX_PECAS];
    int nc = estado_.sem_apoio(viz, nv, cond, Construcoes::MAX_PECAS);
    for (int k = 0; k < nc; k++) {
        bool tem = false;
        for (int j = 0; j < n_desabar_ && !tem; j++) tem = desabar_[j] == cond[k];
        if (!tem && n_desabar_ < Construcoes::MAX_PECAS) desabar_[n_desabar_++] = cond[k];
    }
}

void Obras::processar(Lutador& l, const EventosCombate& ev, u32 tick) {
    for (int k = 0; k < ev.n_mundo; k++) {
        int id = peca_do_colisor(ev.mundo[k].colisor);
        if (id >= 0) danificar(id, ev.mundo[k].dano * cfg_.dano_armas, &l, false, tick);
    }
    if (ev.golpe_mundo) {
        int c = ev.golpe_colisor;
        int id = peca_do_colisor(c);
        const BancoItens& it = l.rec()->itens;
        f32 dano = it.ferramenta(it.picareta()).dano_construcao;
        if (id >= 0) {
            danificar(id, dano, &l, true, tick);
        } else if (c >= 0 && c < MundoColisao::MAX_COLISORES && g_inst_do_col[c] >= 0) {
            // props: árvores dão madeira, rochas dão pedra (não são destruídos)
            int modelo_mapa = mapa_->instancia(g_inst_do_col[c]).modelo;
            int cat = modelo_mapa < 256 ? coleta_cat_[modelo_mapa] : 0;
            if (cat) {
                int n = l.comb.inv.por_material(tipo_material(cat == 1 ? 0 : 1), cat == 1 ? cfg_.coleta_arvore : cfg_.coleta_pedra);
                l.stats.coleta += n;
                coleta_props++;
            }
        }
    }
}

void Obras::passo(u32 tick) {
    // peças em obra ganham vida até o máximo no tempo do material
    for (int id = n_mapa_; id < estado_.n(); id++) {
        if (!em_obra_[id]) continue;
        Peca& p = estado_.peca_mut(id);
        if (!p.ativa || p.obra <= 0) { em_obra_[id] = 0; continue; }
        const MaterialConstrucao& m = cfg_.materiais[p.material];
        f32 passos = m.tempo_s * 30.0f;
        f32 ganho = p.vida_max * (1.0f - m.vida_inicial) / passos;
        p.obra = fmaxf(0.0f, p.obra - 1.0f / passos);
        p.vida = fminf(p.vida_max, p.vida + ganho);
    }
    // desabamento em lotes (evita picos com estruturas grandes)
    int n = cfg_.desabar_por_tick, j = 0;
    while (n > 0 && j < n_desabar_) {
        int id = desabar_[j++];
        if (id >= 0 && id < estado_.n() && estado_.peca(id).ativa) {
            destruir(id, true);
            n--;
        }
    }
    if (j > 0) {
        memmove(desabar_, desabar_ + j, (n_desabar_ - j) * sizeof(int));
        n_desabar_ -= j;
    }
    // componentes da navegação: depois que paredes caem, no máximo a cada 3 s
    if (nav_ && nav_->componentes_sujas() && tick % 90 == 0) nav_->atualizar_componentes();
}

void Obras::reiniciar() {
    for (int id = n_mapa_; id < estado_.n(); id++)
        if (estado_.peca(id).ativa) {
            colisores(id, false);
            estado_.remover(id);
        }
    if (mundo_) mundo_->limpar_dinamicos();
    for (int i = 0; i < MundoColisao::MAX_COLISORES; i++)
        if (peca_col_[i] >= n_mapa_) peca_col_[i] = -1;
    for (int id = 0; id < n_mapa_; id++) {
        Peca& p = estado_.peca_mut(id);
        if (!p.ativa) {
            Peca q = p;
            q.vida = q.vida_max;
            estado_.adicionar(q, id);
        } else {
            p.vida = p.vida_max;
        }
    }
    if (nav_) nav_->restaurar_arestas();
    memset(oculta_, 0, sizeof oculta_);
    memset(em_obra_, 0, sizeof em_obra_);
    n_desabar_ = 0;
    construidas = destruidas = desabaram = recusadas = coleta_props = 0;
}
