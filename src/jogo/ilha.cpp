#include "ilha.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "conteudo/textura.h"
#include "nucleo/fonte.h"
#include "nucleo/formato.h"
#include "render3d/instancia.h"

namespace {
const f32 GRAUS = 3.14159265f / 180.0f;
const Cor BRANCO = rgb(0xf6f3ec), TINTA = rgb(0x15161c), AMARELO = rgb(0xffc93c);
const f32 MARGEM_SETOR = 8.0f;  // instâncias passam um pouco da borda do setor

void card(ListaDesenho2D& l, f32 x, f32 y, f32 w, f32 h) {
    l.retangulo(x + 4, y + 4, w, h, rgb(0x15161c, 140));
    l.retangulo(x, y, w, h, rgb(0x101c33, 215));
    l.moldura(x, y, w, h, 2, TINTA);
}

// T(pos) · Ry(rot) · S(escala), sem multiplicar matrizes.
Mat4 matriz_instancia(const InstanciaMapa& k) {
    Mat4 m = Mat4::identidade();
    f32 c = cosf(k.rot * GRAUS) * k.escala, s = sinf(k.rot * GRAUS) * k.escala;
    m(0, 0) = c; m(0, 2) = s;
    m(1, 1) = k.escala;
    m(2, 0) = -s; m(2, 2) = c;
    m(0, 3) = k.x; m(1, 3) = k.y; m(2, 3) = k.z;
    return m;
}

// Seta do jogador (triângulo) no mapa: ponta para onde a câmera olha.
void seta(ListaDesenho2D& l, f32 x, f32 y, f32 yaw, f32 tam, Cor cor) {
    f32 fx = -sinf(yaw), fy = -cosf(yaw);  // −z = para cima no mapa
    f32 rx = -fy, ry = fx;
    f32 xs[4] = {x + fx * tam, x - fx * tam * 0.6f + rx * tam * 0.7f, x - fx * tam * 0.6f - rx * tam * 0.7f, x - fx * tam * 0.3f};
    f32 ys[4] = {y + fy * tam, y - fy * tam * 0.6f + ry * tam * 0.7f, y - fy * tam * 0.6f - ry * tam * 0.7f, y - fy * tam * 0.3f};
    f32 x2[4] = {xs[0], xs[1], xs[3], xs[2]}, y2[4] = {ys[0], ys[1], ys[3], ys[2]};
    l.quad(x2, y2, cor);
}
}  // namespace

bool Ilha::iniciar(const Pacote& pak, Arena& arena, char* erro, int ne) {
    u32 tam = 0;
    char e[96];
    const u8* d = pak.arquivo("mapa/ilha.bmap", &tam);
    if (!d || !mapa_.carregar(d, tam, e, sizeof e)) { snprintf(erro, ne, "mapa: %s", d ? e : "mapa/ilha.bmap ausente"); return false; }
    if (mapa_.n_modelos() > MAX_MODELOS) { snprintf(erro, ne, "mapa com %d modelos (máximo %d)", mapa_.n_modelos(), MAX_MODELOS); return false; }
    if (mapa_.n_instancias() > MAX_INSTANCIAS) { snprintf(erro, ne, "mapa com instâncias demais"); return false; }
    if (!bib_.iniciar(&pak, arena, mapa_.n_modelos() + Jogador::N_TRAJES * 3 + Jogador::MAX_ITENS + 8 + 36)) { snprintf(erro, ne, "sem memória para os modelos do mapa"); return false; }
    for (int i = 0; i < mapa_.n_modelos(); i++) {
        int k = bib_.carregar(mapa_.modelo(i).nome, erro, ne);
        if (k < 0) return false;
        bib_de_[i] = static_cast<i16>(k);
    }
    if (!jogador_.iniciar(pak, bib_, erro, ne)) return false;
    if (!hc_.iniciar(pak, bib_, arena, jogador_.itens(), erro, ne)) return false;
    d = pak.arquivo("mapa/ilha.bnav", &tam);
    if (!d || !nav_.carregar(d, tam, e, sizeof e)) { snprintf(erro, ne, "navegação: %s", d ? e : "mapa/ilha.bnav ausente"); return false; }
    if (!grupo_.iniciar(pak, &jogador_.recursos(), &mapa_, &nav_, erro, ne)) return false;
    if (!partida_.iniciar(pak, &mapa_, erro, ne)) return false;
    if ((modelo_onibus_ = bib_.carregar("onibus_01", erro, ne)) < 0) return false;
    // Loot da partida (loot_server.gd): os baús do mapa e os pontos de loot; sem reabastecer.
    loot_.iniciar(&jogador_.itens(), 20261116);  // a semente da ilha do Ventania
    loot_.reabastecer = false;
    for (int i = 0; i < mapa_.n_instancias() && i < MAX_INSTANCIAS; i++) {
        const InstanciaMapa& k = mapa_.instancia(i);
        bau_da_inst_[i] = -1;
        if (k.categoria == CAT_BAU) {
            bau_da_inst_[i] = static_cast<i16>(loot_.n_baus());
            loot_.adicionar_bau(Vec3(k.x, k.y, k.z), k.rot);
        }
    }
    for (int i = 0; i < mapa_.n_pontos_loot(); i++) loot_.adicionar_ponto(mapa_.ponto_loot(i));
    loot_.sortear_pontos();
    // Colisão: peças, props e baús (as estradas não colidem), o relevo e o limite da
    // costa (ilha_ventania.gd _limite_costa: 160 caixas a 9 m da praia).
    mundo_.limpar(304.0f);
    mundo_.definir_chao(false);
    mundo_.definir_relevo(&mapa_.relevo());
    for (int i = 0; i < mapa_.n_instancias(); i++) {
        const InstanciaMapa& k = mapa_.instancia(i);
        col_ini_[i] = static_cast<u16>(mundo_.n());
        col_n_[i] = 0;
        if (k.categoria == CAT_ESTRADA) continue;
        col_n_[i] = static_cast<u8>(mundo_.adicionar_modelo(bib_[bib_de_[k.modelo]], Vec3(k.x, k.y, k.z), k.rot, k.escala));
    }
    const int N_COSTA = 160;
    for (int k = 0; k < N_COSTA; k++) {
        f32 a0 = k * 2 * 3.14159265f / N_COSTA, a1 = (k + 1) * 2 * 3.14159265f / N_COSTA;
        f32 r0 = mapa_.raio_costa(a0) + 9.0f, r1 = mapa_.raio_costa(a1) + 9.0f;
        f32 x0 = cosf(a0) * r0, z0 = sinf(a0) * r0, x1 = cosf(a1) * r1, z1 = sinf(a1) * r1;
        f32 dx = x1 - x0, dz = z1 - z0, L = sqrtf(dx * dx + dz * dz);
        mundo_.adicionar_caixa(Vec3((x0 + x1) * 0.5f, 50.0f, (z0 + z1) * 0.5f), -atan2f(dz, dx) / GRAUS,
                               Vec3(-(L + 1.5f) * 0.5f, -70.0f, -1.0f), Vec3((L + 1.5f) * 0.5f, 70.0f, 1.0f));
    }
    if (mundo_.descartados() > 0) { snprintf(erro, ne, "colisão: %d colisores ou referências descartados", mundo_.descartados()); return false; }
    mundo_.fixar_base();  // daqui em diante, só as construções dos jogadores (Etapa 9)
    if (!obras_.iniciar(pak, &mapa_, &mundo_, &nav_, &bib_, col_ini_, col_n_, erro, ne)) return false;
    grupo_.obras = &obras_;
    if (!terreno_.iniciar(mapa_, arena)) { snprintf(erro, ne, "sem memória para o relevo"); return false; }
    terreno_.dist_max = dist_visao;
    TexturaBrisa tex;
    d = pak.arquivo("texturas/minimapa.btex", &tam);
    if (d && tex.carregar(d, tam, e, sizeof e)) tex_minimapa_ = plataforma::registrar_textura(tex);
    d = pak.arquivo("texturas/sombra_blob.btex", &tam);
    if (d && tex.carregar(d, tam, e, sizeof e)) tex_sombra_ = plataforma::registrar_textura(tex);
    // Começa no primeiro ponto de início de partida do Ventania, olhando para o centro.
    Vec3 s = mapa_.spawn(0);
    ir_para(s.x, s.z, atan2f(s.x, s.z) / GRAUS);
    return true;
}

void Ilha::ir_para(f32 x, f32 z, f32 yaw, f32 pitch) {
    f32 y = mapa_.relevo().altura(x, z);
    jogador_.reposicionar(Vec3(x, y + 0.05f, z), yaw);
    // assenta no chão (pisos de casa, se houver) sem mexer no x e z
    Controle parado;
    EstadoControle e;
    e.modo = ModoControle::ANALOGICO;
    parado.ler(e);
    parado.iniciar_passo();
    EventosCombate ev;
    for (int i = 0; i < 8; i++) jogador_.passo(parado, mundo_, loot_, nullptr, 0, passos_, true, ev);
    jogador_.reposicionar(jogador_.personagem().pos, yaw, pitch);
    for (int i = 0; i < 2; i++) jogador_.passo(parado, mundo_, loot_, nullptr, 0, passos_, true, ev);
}

void Ilha::passo(const Controle& c) {
    passos_++;
    if (c.pressionou(BT_START)) hud_ = !hud_;
    // Atalhos de depuração (L1 + R1 + …): SELECT troca o caminho de desenho; ● troca o traje.
    bool atalho = c.segurando(BT_L1) && c.segurando(BT_R1);
    if (atalho && c.pressionou(BT_SELECT)) {
        Caminho3D o = caminho_ == Caminho3D::VU1 ? Caminho3D::EE : Caminho3D::VU1;
        if (plataforma::caminho_disponivel(o)) caminho_ = o;
    }
    if (atalho && c.pressionou(BT_CIRCULO)) jogador_.definir_traje(jogador_.traje() + 1);
    if (c.pressionou(BT_CIMA) && !hc_.inventario_aberto()) mapa_cheio_ = !mapa_cheio_;
    bool bloquear = (!atalho && !resultado_ && hc_.controlar_inventario(c, jogador_, loot_, mundo_)) || hc_.inventario_aberto() ||
                    mapa_cheio_;
    if (partida_.ativa()) controlar_partida(c);
    controlar_construcao(c, &bloquear);
    // Com a tela de resultado aberta, o personagem não recebe o controle.
    Controle parado;
    if (resultado_) {
        EstadoControle e;
        e.modo = ModoControle::ANALOGICO;
        parado.ler(e);
        parado.iniciar_passo();
    }
    const Controle& cj = resultado_ ? parado : c;
    ev_ = EventosCombate();
    if (bots_ativos_) grupo_.pensar(&jogador_.lutador(), mundo_, loot_, passos_);
    AlvoCombate alvos[GrupoBots::MAX_LUTADORES];
    int na = bots_ativos_ ? grupo_.alvos(&jogador_.lutador(), nullptr, alvos) : 0;
    jogador_.passo(cj, mundo_, loot_, alvos, na, passos_, bloquear, ev_);
    obras_.processar(jogador_.lutador(), ev_, passos_);
    if (bots_ativos_) {
        grupo_.processar(jogador_.lutador(), ev_, &jogador_.lutador(), loot_, passos_);
        grupo_.simular(&jogador_.lutador(), mundo_, loot_, passos_);
        partida_.passo(passos_);
        // o jogador eliminado reaparece em 4 s (fora da partida BR, como no treino do Ventania)
        Lutador& j = jogador_.lutador();
        if (!j.vivo && jogador_reviver_ == 0) jogador_reviver_ = passos_ + GrupoBots::REAPARECER;
        if (!j.vivo && grupo_.reaparecer && !partida_.ativa() && passos_ >= jogador_reviver_) {
            jogador_reviver_ = 0;
            j.vivo = true;
            j.comb.iniciar(&jogador_.itens(), Jogador::ID);
            Vec3 s = mapa_.spawn(static_cast<int>(passos_ % static_cast<u32>(mapa_.n_spawns())));
            ir_para(s.x, s.z, atan2f(s.x, s.z) / GRAUS);
        }
    }
    obras_.passo(passos_);
    loot_.atualizar(passos_, 1.0f / 30.0f);
    hc_.registrar(ev_, jogador_);
    hc_.passo();
    // Caiu para fora do mundo (não deveria): volta para o início.
    if (jogador_.personagem().queda == NO_CHAO_NORMAL && jogador_.personagem().pos.y < mapa_.nivel_mar() - 30.0f) {
        Vec3 s = mapa_.spawn(0);
        ir_para(s.x, s.z, 0);
    }
}

void Ilha::ativar_bots(int n, u32 semente, bool reaparecer, bool com_jogador) {
    partida_.encerrar();  // treino livre (ou teste): sem partida BR
    grupo_.partida = nullptr;
    resultado_ = resultado_fim_ = false;
    jogador_.espectar(nullptr);
    jogador_.lutador().p.queda = NO_CHAO_NORMAL;
    grupo_.reaparecer = reaparecer;
    grupo_.povoar(n, semente, 1);
    bots_ativos_ = n > 0;
    com_jogador_ = com_jogador;
    Lutador& j = jogador_.lutador();
    j.vivo = com_jogador;  // fora: partida só de bots (teste de aceite)
    if (com_jogador) {
        j.comb.vit = Vitais();
        jogador_reviver_ = 0;
    }
}

void Ilha::passo_sem_jogador() {
    passos_++;
    grupo_.pensar(nullptr, mundo_, loot_, passos_);
    grupo_.simular(nullptr, mundo_, loot_, passos_);
    partida_.passo(passos_);
    obras_.passo(passos_);
    loot_.atualizar(passos_, 1.0f / 30.0f);
}

void Ilha::comecar_partida(u32 semente, bool com_jogador, int n_bots) {
    semente_partida_ = semente;
    obras_.reiniciar();  // as casas do mapa inteiras, sem as construções da partida anterior
    construindo_ = false;
    escolha_ = material_ = 0;
    ativar_bots(n_bots, semente, false, com_jogador);
    grupo_.partida = &partida_;
    Lutador* todos[PartidaBR::MAX];
    int n = 0;
    if (com_jogador) {
        Vec3 s = mapa_.spawn(0);
        ir_para(s.x, s.z, atan2f(s.x, s.z) / GRAUS);
        todos[n++] = &jogador_.lutador();
    }
    for (int i = 0; i < grupo_.n_bots() && n < PartidaBR::MAX; i++) todos[n++] = &grupo_.bot(i);
    partida_.comecar(semente, todos, n, passos_, loot_, &grupo_);
    eliminado_em_ = 0;
}

// Espectador, resultado e "jogar de novo" (tela_resultado.gd / game.gd _assistir).
void Ilha::controlar_partida(const Controle& c) {
    Lutador& j = jogador_.lutador();
    if (!com_jogador_) return;
    if (!j.vivo && eliminado_em_ == 0) eliminado_em_ = passos_;
    // resultado: 2 s depois de ser eliminado, ou no fim da partida (depois de fim_s)
    if (!resultado_ && !resultado_fim_ && partida_.acabou()) { resultado_ = true; resultado_fim_ = true; }
    if (!resultado_ && eliminado_em_ && passos_ == eliminado_em_ + 60) resultado_ = true;
    if (resultado_) {
        if (c.pressionou(BT_XIS)) { comecar_partida(semente_partida_ + 1); return; }
        if (c.pressionou(BT_TRIANGULO) && partida_.estado() != PART_FIM) resultado_ = false;  // ASSISTIR
        return;
    }
    if (j.vivo) { jogador_.espectar(nullptr); return; }
    // Assistindo: quem eliminou (se vivo) ou o próximo vivo; ✕ troca.
    const Lutador* e = jogador_.espectado();
    bool trocar = c.pressionou(BT_XIS);
    if (e && e->vivo && !trocar) return;
    const Lutador* novo = nullptr;
    if (!e && grupo_.quem_eliminou_jogador > 1)
        for (int i = 0; i < grupo_.n_bots(); i++)
            if (grupo_.bot(i).id == grupo_.quem_eliminou_jogador && grupo_.bot(i).vivo) novo = &grupo_.bot(i);
    int ini = 0;
    for (int i = 0; i < grupo_.n_bots(); i++)
        if (&grupo_.bot(i) == e) ini = i + 1;
    for (int k = 0; k < grupo_.n_bots() && !novo; k++) {
        const Lutador& b = grupo_.bot((ini + k) % grupo_.n_bots());
        if (b.vivo) novo = &b;
    }
    jogador_.espectar(novo);
}

void Ilha::montar_bots(Cena3D& cena) {
    if (!bots_ativos_) return;
    Frustum fr = Frustum::de(cena.camera.vp);
    Vec3 cam = cena.camera.posicao;
    for (int i = 0; i < grupo_.n_bots(); i++) {
        Lutador& b = grupo_.bot(i);
        if (!b.vivo) continue;
        Vec3 d = b.p.pos - cam;
        f32 dist = sqrtf(ponto(d, d));
        if (dist > 150.0f || fr.esfera(b.p.pos + Vec3(0, 0.9f, 0), 1.1f) == 0) continue;
        b.montar(cena, mundo_, dist < 18.0f ? 0 : (dist < 55.0f ? 1 : 2), dist < 40.0f);
    }
}

// Nomes acima dos bots perto (como os jogadores do Ventania).
void Ilha::hud_bots(ListaDesenho2D& l, const Camera3D& cam) const {
    if (!bots_ativos_) return;
    for (int i = 0; i < grupo_.n_bots(); i++) {
        const Lutador& b = grupo_.bot(i);
        if (!b.vivo || b.p.queda == NO_ONIBUS) continue;
        Vec3 p = b.p.pos + Vec3(0, 2.05f, 0), d = p - cam.posicao;
        if (ponto(d, d) > 30.0f * 30.0f) continue;
        Vec4 c = transformar(cam.vp, p);
        if (c.w < cam.perto) continue;
        f32 x = 320.0f + 320.0f * c.x / c.w, y = 224.0f - 224.0f * c.y / c.w;
        if (x < 0 || x > 640 || y < 0 || y > 448) continue;
        fonte::desenhar_adesivo(l, x - fonte::largura(b.nome, 1) * 0.5f, y - 10, 1, BRANCO, TINTA, 1, 0, b.nome);
    }
}

const char* Ilha::regiao() const {
    int r = mapa_.regiao(jogador_.personagem().pos.x, jogador_.personagem().pos.z);
    return r >= 0 ? mapa_.poi(r).nome : nullptr;
}

void Ilha::montar_mapa(Cena3D& cena) {
    est_ = EstatisticasIlha();
    Frustum fr = Frustum::de(cena.camera.vp);
    Vec3 cam = cena.camera.posicao;
    terreno_.montar(cena, fr, cam, est_.terreno);
    const int S = mapa_.setores_lado();
    const f32 T = mapa_.tam_setor(), o = mapa_.origem();
    for (int sj = 0; sj < S; sj++)
        for (int si = 0; si < S; si++) {
            const SetorMapa& s = mapa_.setor(si, sj);
            if (s.n == 0) continue;
            Vec3 c(o + (si + 0.5f) * T, (s.ymin + s.ymax) * 0.5f, o + (sj + 0.5f) * T);
            f32 hy = (s.ymax - s.ymin) * 0.5f;
            f32 r = sqrtf(T * T * 0.5f + hy * hy) + MARGEM_SETOR;
            f32 dx = c.x - cam.x, dz = c.z - cam.z;
            if (sqrtf(dx * dx + dz * dz) - r > dist_visao) continue;
            if (fr.esfera(c, r) == 0) continue;
            est_.setores++;
            for (u32 i = s.inicio; i < s.inicio + s.n; i++) {
                const InstanciaMapa& k = mapa_.instancia(static_cast<int>(i));
                est_.instancias++;
                if (k.categoria == CAT_PECA && !obras_.instancia_visivel(static_cast<int>(i))) continue;  // destruída
                const ModeloMapa& mm = mapa_.modelo(k.modelo);
                f32 ex = k.x - cam.x, ey = k.y - cam.y, ez = k.z - cam.z;
                f32 dist = sqrtf(ex * ex + ey * ey + ez * ez);
                if (dist - k.raio > mm.dist_max || dist - k.raio > dist_visao) continue;
                int qual = k.modelo;
                // Cadeia de LODs: cada entrada aponta para a próxima (LOD1 → LOD2).
                if (mm.lod >= 0 && dist > mm.dist_lod) {
                    est_.em_lod1++;
                    do { qual = mapa_.modelo(qual).lod; } while (mapa_.modelo(qual).lod >= 0 && dist > mapa_.modelo(qual).dist_lod);
                }
                const ModeloBrisa& m = bib_[bib_de_[qual]];
                const Pose* pose = k.categoria == CAT_BAU && bau_da_inst_[i] >= 0 && qual == k.modelo
                                       ? hc_.pose_bau(loot_.bau(bau_da_inst_[i]).tampa) : nullptr;
                if (adicionar_modelo(cena, m, pose, matriz_instancia(k)) > 0) {
                    est_.desenhadas++;
                    est_.triangulos_instancias += m.triangulos();
                    if (k.categoria < N_CATEGORIAS) est_.tris_categoria[k.categoria] += m.triangulos();
                }
                if (k.categoria == CAT_BAU && dist < 40.0f) cena.sombra(Vec3(k.x, k.y, k.z), 0.75f);
            }
        }
}

void Ilha::montar(Cena3D& cena, ListaDesenho2D& l, const EstatisticasQuadro& est, const Estatisticas3D& e3d,
                  const InfoPlataforma& info) {
    u64 t0 = plataforma::tempo_us();
    cena.limpar();
    cena.ceu = rgb(0x8fd3ff);           // fundo do Ventania (ilha_ventania.gd _ambiente)
    cena.neblina.cor = rgb(0xcfe9ff);
    cena.neblina.inicio = 60.0f;
    cena.neblina.fim = dist_visao;
    cena.luz.direcao = Vec3(-0.369f, 0.766f, 0.527f);  // sol (−50°, −35°), como no Ventania
    cena.luz.limiar = 0.08f;
    cena.luz.suavidade = 0.06f;
    cena.luz.luz = Vec3(1.32f, 1.28f, 1.36f);
    cena.luz.sombra = Vec3(0.74f, 0.82f, 0.95f);
    cena.textura_sombra = tex_sombra_;
    jogador_.montar(cena, bib_, mundo_, &loot_, 4.0f / 3.0f);
    montar_mapa(cena);
    montar_bots(cena);
    montar_partida(cena);
    montar_obras(cena);
    hc_.montar_loot(cena, loot_, bib_, jogador_, passos_ / 30.0f);
    est_.cpu_corte_us = static_cast<u32>(plataforma::tempo_us() - t0);
    l.limpar(cena.ceu);
    if (mapa_cheio_) {
        card(l, 112, 16, 416, 416);
        minimapa(l, 120, 24, 400, 300.0f);
        for (int p = 0; p < mapa_.n_pois(); p++) {
            const PoiMapa& q = mapa_.poi(p);
            f32 px = 120 + (q.x - mapa_.origem()) / 600.0f * 400, py = 24 + (q.z - mapa_.origem()) / 600.0f * 400;
            fonte::desenhar_adesivo(l, px - fonte::largura(q.nome, 1) * 0.5f, py - 5, 1, BRANCO, TINTA, 1, 0, q.nome);
        }
    }
    if (hud_) hud(l, est, e3d, info);
    if (!mapa_cheio_) {
        hud_bots(l, cena.camera);
        // eliminado (assistindo ou no resultado): sem a barra de itens e a vida
        if (jogador_.lutador().vivo || !partida_.ativa()) {
            if (construindo_) hud_construcao(l, cena.camera);
            else hc_.desenhar(l, jogador_, loot_, cena.camera);
            if (jogador_.lutador().vivo) hud_materiais(l);
        }
    }
    if (partida_.ativa()) hud_partida(l);
    if (bots_ativos_ && hud_) {
        // vivos e o feed de eliminações (canto direito, abaixo do minimapa)
        char t[64];
        snprintf(t, sizeof t, "%d VIVOS", partida_.ativa() ? partida_.vivos() : grupo_.vivos(com_jogador_ ? &jogador_.lutador() : nullptr));
        f32 yv = partida_.ativa() ? 250.0f : 240.0f;
        fonte::desenhar_adesivo(l, 624 - fonte::largura(t, 2), yv, 2, BRANCO, TINTA, 1, 1, t);
        for (int i = 0; i < grupo_.n_feed(); i++) {
            const Eliminacao& f = grupo_.feed(i);
            if (passos_ - f.tick > 30 * 8) continue;
            char linha[80];
            snprintf(linha, sizeof linha, "%s > %s", f.quem, f.vitima);
            fonte::desenhar_adesivo(l, 624 - fonte::largura(linha, 1), yv + 22 + i * 12, 1, BRANCO, TINTA, 1, 0, linha);
        }
    }
    if (resultado_) { tela_resultado(l); return; }
    if (bots_ativos_ && com_jogador_ && !jogador_.lutador().vivo && !(partida_.ativa() && jogador_.espectado())) {
        char t[64];
        snprintf(t, sizeof t, "ELIMINADO POR %s", grupo_.nome_quem_eliminou);
        fonte::desenhar_adesivo(l, 320 - fonte::largura(t, 3) * 0.5f, 180, 3, rgb(0xff6b6b), TINTA, 2, 2, t);
        if (grupo_.reaparecer && !partida_.ativa()) {
            snprintf(t, sizeof t, "VOLTA EM %u S", static_cast<unsigned>((jogador_reviver_ > passos_ ? jogador_reviver_ - passos_ : 0) / 30 + 1));
            fonte::desenhar_adesivo(l, 320 - fonte::largura(t, 2) * 0.5f, 214, 2, BRANCO, TINTA, 1, 1, t);
        }
    }
}

// Minimapa (norte para cima): a textura de 600 m recortada em volta do jogador.
void Ilha::minimapa(ListaDesenho2D& l, f32 x, f32 y, f32 tam, f32 raio) const {
    const Lutador* foco = !jogador_.lutador().vivo && jogador_.espectado() ? jogador_.espectado() : &jogador_.lutador();
    const Personagem& p = foco->p;
    f32 o = mapa_.origem();
    // Centro da janela preso para ela não sair da textura.
    f32 cx = fminf(fmaxf(p.pos.x, o + raio), o + 600 - raio), cz = fminf(fmaxf(p.pos.z, o + raio), o + 600 - raio);
    f32 u0 = (cx - raio - o) / 600.0f, v0 = (cz - raio - o) / 600.0f, u1 = (cx + raio - o) / 600.0f, v1 = (cz + raio - o) / 600.0f;
    if (tex_minimapa_ >= 0) l.sprite_uv(x, y, tam, tam, tex_minimapa_, u0, v0, u1, v1);
    // Etapa 8: a rota do ônibus, a zona segura atual (roxo) e a próxima (branco), recortadas na janela.
    auto para_tela = [&](f32 wx, f32 wz, f32* sx, f32* sy) {
        *sx = x + (wx - (cx - raio)) / (2 * raio) * tam;
        *sy = y + (wz - (cz - raio)) / (2 * raio) * tam;
        return *sx >= x && *sy >= y && *sx <= x + tam && *sy <= y + tam;
    };
    auto anel = [&](f32 zx, f32 zz, f32 zr, f32 e, Cor cor) {
        const int SEG = 64;
        for (int k = 0; k < SEG; k++) {
            f32 a0 = k * 6.2831853f / SEG, a1 = (k + 1) * 6.2831853f / SEG, sx0, sy0, sx1, sy1;
            bool d0 = para_tela(zx + cosf(a0) * zr, zz + sinf(a0) * zr, &sx0, &sy0);
            bool d1 = para_tela(zx + cosf(a1) * zr, zz + sinf(a1) * zr, &sx1, &sy1);
            if (d0 && d1) desenhar_linha(l, sx0, sy0, sx1, sy1, e, cor);
        }
    };
    if (partida_.ativa()) {
        int est = partida_.estado();
        if (est == PART_CONTAGEM || est == PART_ONIBUS) {
            const Onibus& ob = partida_.onibus();
            const int N = 48;
            for (int k = 0; k < N; k++) {
                if (k % 2) continue;  // tracejada
                Vec3 a = ob.inicio + (ob.fim - ob.inicio) * (static_cast<f32>(k) / N);
                Vec3 b = ob.inicio + (ob.fim - ob.inicio) * (static_cast<f32>(k + 1) / N);
                f32 sx0, sy0, sx1, sy1;
                if (para_tela(a.x, a.z, &sx0, &sy0) && para_tela(b.x, b.z, &sx1, &sy1)) desenhar_linha(l, sx0, sy0, sx1, sy1, 2, rgb(0xffd27a));
            }
            Vec3 bp = ob.posicao(passos_);
            f32 bx, by;
            if (est == PART_ONIBUS && para_tela(bp.x, bp.z, &bx, &by)) l.retangulo(bx - 3, by - 3, 6, 6, rgb(0xffd27a));
        } else if (partida_.tem_tormenta()) {
            const Tormenta& tm = partida_.tormenta();
            if (!tm.terminou) anel(tm.para_x, tm.para_z, tm.r_para, 1.5f, BRANCO);
            anel(tm.cx(), tm.cz(), tm.raio(), 2.5f, rgb(0xa45cff));
        }
    }
    f32 px = x + (p.pos.x - (cx - raio)) / (2 * raio) * tam, py = y + (p.pos.z - (cz - raio)) / (2 * raio) * tam;
    seta(l, px, py, jogador_.camera().yaw_rad(), tam > 200 ? 9.0f : 7.0f, TINTA);
    seta(l, px, py, jogador_.camera().yaw_rad(), tam > 200 ? 6.0f : 4.5f, AMARELO);
}

void Ilha::hud(ListaDesenho2D& l, const EstatisticasQuadro& est, const Estatisticas3D& e3d, const InfoPlataforma& info) const {
    char linha[128], a[16], b[16], c[16], d[16], v[16];
    const Personagem& p = jogador_.personagem();
    card(l, 16, 14, 608, 70);
    const char* reg = regiao();
    snprintf(linha, sizeof linha, "ILHA VENTANIA · %s · %s%s%s", caminho_ == Caminho3D::VU1 ? "VU1" : "EE", info.nome,
             reg ? " · " : "", reg ? reg : "");
    fonte::desenhar(l, 26, 20, 2, AMARELO, linha);
    formato::decimal(a, sizeof a, static_cast<u32>(fabsf(p.pos.x) * 10), 10, 1);
    formato::decimal(b, sizeof b, static_cast<u32>(fabsf(p.pos.y) * 10), 10, 1);
    formato::decimal(c, sizeof c, static_cast<u32>(fabsf(p.pos.z) * 10), 10, 1);
    formato::decimal(v, sizeof v, static_cast<u32>(jogador_.animador().velocidade() * 10), 10, 1);
    snprintf(linha, sizeof linha, "X %s%s Y %s%s Z %s%s · %s M/S · %s", p.pos.x < 0 ? "-" : "", a, p.pos.y < 0 ? "-" : "", b,
             p.pos.z < 0 ? "-" : "", c, v, jogador_.animador().estado());
    fonte::desenhar(l, 26, 42, 2, BRANCO, linha);
    formato::decimal(a, sizeof a, e3d.tempo_3d_us, 1000, 1);
    formato::decimal(d, sizeof d, est.fps_x10(), 10, 1);
    snprintf(linha, sizeof linha, "%u OBJ · %u TRI · 3D %s MS · %s FPS", static_cast<unsigned>(est_.desenhadas),
             static_cast<unsigned>(e3d.triangulos_enviados), a, d);
    fonte::desenhar(l, 26, 64, 2, rgb(0xf6f3ec, 190), linha);
    if (!mapa_cheio_) {
        card(l, 484, 92, 140, 140);
        minimapa(l, 486, 94, 136, 110.0f);
    }
}

// ---------------- partida BR (Etapa 8) ----------------

void Ilha::montar_partida(Cena3D& cena) {
    cena.parede.ativa = false;
    if (!partida_.ativa()) return;
    int est = partida_.estado();
    if (est == PART_ONIBUS && modelo_onibus_ >= 0) {
        const Onibus& o = partida_.onibus();
        Vec3 d = o.direcao();
        // o modelo olha para +z: gira para a direção da rota, com um balanço leve
        f32 yaw = atan2f(d.x, d.z);
        f32 bal = sinf(passos_ * 0.07f) * 0.6f;
        adicionar_modelo(cena, bib_[modelo_onibus_], nullptr, Mat4::translacao(o.posicao(passos_) + Vec3(0, bal, 0)) * Mat4::rotacao_y(yaw));
    }
    if (partida_.tem_tormenta()) {
        const Tormenta& t = partida_.tormenta();
        cena.parede.ativa = true;
        cena.parede.cx = t.cx();
        cena.parede.cz = t.cz();
        cena.parede.raio = t.raio();
        cena.parede.tempo = passos_ / 30.0f;
    }
}

namespace {
void tempo_mmss(char* s, int n, int ticks) {
    int seg = (ticks + 29) / 30;
    snprintf(s, n, "%d:%02d", seg / 60, seg % 60);
}
}  // namespace

// Estado da partida (match_hud.gd): contagem, ônibus, fase e tempo da Tormenta, aviso e tela roxa.
void Ilha::hud_partida(ListaDesenho2D& l) const {
    char topo[96] = "", sub[96] = "", entrada[96] = "", tt[16];
    const Lutador& j = jogador_.lutador();
    int est = partida_.estado();
    int resta = partida_.ticks_restantes(passos_);
    tempo_mmss(tt, sizeof tt, resta);
    switch (est) {
    case PART_CONTAGEM:
        snprintf(topo, sizeof topo, "A PARTIDA COMEÇA EM %d", (resta + 29) / 30);
        snprintf(sub, sizeof sub, "ÔNIBUS DOS VENTOS · %d JOGADORES", partida_.total());
        break;
    case PART_ONIBUS:
        snprintf(topo, sizeof topo, "ÔNIBUS DOS VENTOS · %d JOGADORES", partida_.total());
        snprintf(sub, sizeof sub, "SALTE SOBRE A ILHA · AS PORTAS FECHAM EM %s", tt);
        break;
    case PART_JOGO: {
        const Tormenta& t = partida_.tormenta();
        if (t.terminou) snprintf(sub, sizeof sub, "TORMENTA: ZONA FINAL");
        else snprintf(sub, sizeof sub, "FASE %d/%d · %s %s", t.fase + 1, t.n_fases(), t.fechando ? "TORMENTA FECHANDO:" : "TORMENTA FECHA EM", tt);
        break;
    }
    case PART_FIM:
        snprintf(topo, sizeof topo, "VITÓRIA DE %s!", partida_.nome_vencedor());
        break;
    default: break;
    }
    if (com_jogador_ && j.vivo) {
        if (j.p.queda == NO_ONIBUS) snprintf(entrada, sizeof entrada, partida_.onibus().portas_abertas(passos_) ? "SALTAR" : "AS PORTAS ABREM SOBRE A ILHA");
        else if (j.p.queda == QUEDA_LIVRE) snprintf(entrada, sizeof entrada, "QUEDA LIVRE · OLHE PARA BAIXO PARA MERGULHAR");
        else if (j.p.queda == PLANADOR) snprintf(entrada, sizeof entrada, "PLANANDO");
    }
    // tela roxa e aviso dentro da Tormenta
    bool na_tormenta = com_jogador_ && j.vivo && partida_.tem_tormenta() && partida_.tormenta().fora(j.p.pos);
    if (na_tormenta) {
        l.retangulo(0, 0, 640, 448, rgb(0x7326d9, 46));
        char av[64];
        snprintf(av, sizeof av, "VOCÊ ESTÁ NA TORMENTA! (-%d/S)", partida_.tormenta().dano_por_segundo());
        fonte::desenhar_adesivo(l, 320 - fonte::largura(av, 2) * 0.5f, 280, 2, rgb(0xe2b8ff), TINTA, 1, 1, av);
    }
    if (topo[0]) {
        int e = fonte::largura(topo, 3) <= 430 ? 3 : 2;  // não invade o minimapa
        fonte::desenhar_adesivo(l, 290 - fonte::largura(topo, e) * 0.5f, 104, e, BRANCO, TINTA, 2, 2, topo);
    }
    if (sub[0]) {
        f32 y = topo[0] ? 136.0f : 236.0f;
        f32 x = topo[0] ? 290 - fonte::largura(sub, 1) * 0.5f : 624 - fonte::largura(sub, 1);
        fonte::desenhar_adesivo(l, x, y, 1, BRANCO, TINTA, 1, 0, sub);
    }
    if (entrada[0]) {
        bool botao = j.p.queda == NO_ONIBUS && partida_.onibus().portas_abertas(passos_);
        f32 w = fonte::largura(entrada, 2) + (botao ? 24 : 0), x = 320 - w * 0.5f;
        if (botao) desenhar_botao(l, x, 304, 18, BOTAO_XIS);
        fonte::desenhar_adesivo(l, x + (botao ? 24 : 0), 306, 2, rgb(0xffd27a), TINTA, 1, 1, entrada);
    }
    if (com_jogador_ && !j.vivo && jogador_.espectado() && !resultado_) {
        char a[80];
        snprintf(a, sizeof a, "ASSISTINDO %s", jogador_.espectado()->nome);
        f32 w = fonte::largura(a, 2) + fonte::largura("PRÓXIMO", 1) + 44, x = 320 - w * 0.5f;
        fonte::desenhar_adesivo(l, x, 400, 2, BRANCO, TINTA, 1, 1, a);
        x += fonte::largura(a, 2) + 14;
        desenhar_botao(l, x, 399, 16, BOTAO_XIS);
        fonte::desenhar_adesivo(l, x + 20, 404, 1, BRANCO, TINTA, 1, 0, "PRÓXIMO");
    }
}

// Tela de resultado (tela_resultado.gd): título, colocação e as estatísticas.
void Ilha::tela_resultado(ListaDesenho2D& l) const {
    ResultadoPartida r = partida_.resultado(Jogador::ID);
    l.retangulo(0, 0, 640, 448, rgb(0x101c33, 150));
    card(l, 150, 50, 340, 348);
    char t[96];
    if (r.venceu) snprintf(t, sizeof t, "VITÓRIA!");
    else snprintf(t, sizeof t, "#%d DE %d", r.colocacao, r.total);
    fonte::desenhar_adesivo(l, 320 - fonte::largura(t, 4) * 0.5f, 66, 4, r.venceu ? AMARELO : BRANCO, TINTA, 2, 2, t);
    if (r.venceu) snprintf(t, sizeof t, "%s É O ÚLTIMO DE PÉ ENTRE %d JOGADORES", jogador_.lutador().nome, r.total);
    else if (r.vencedor[0]) snprintf(t, sizeof t, "%s · VENCEDOR: %s", jogador_.lutador().nome, r.vencedor);
    else snprintf(t, sizeof t, "%s · A PARTIDA CONTINUA", jogador_.lutador().nome);
    fonte::desenhar(l, 320 - fonte::largura(t, 1) * 0.5f, 110, 1, BRANCO, t);
    char v[24];
    struct { const char* nome; int valor; } linhas[] = {
        {"ELIMINAÇÕES", r.eliminacoes}, {"TEMPO VIVO", -1}, {"DANO CAUSADO", r.dano}, {"BAÚS ABERTOS", r.baus}, {"CURAS USADAS", r.curas},
        {"MATERIAIS COLETADOS", r.coleta}, {"CONSTRUÇÕES", r.construcoes}};
    for (int i = 0; i < 7; i++) {
        f32 y = 130 + i * 26;
        l.retangulo(176, y - 4, 288, 22, rgb(0x15161c, 120));
        fonte::desenhar(l, 186, y + 1, 2, BRANCO, linhas[i].nome);
        if (linhas[i].valor < 0) snprintf(v, sizeof v, "%d:%02d", r.tempo_s / 60, r.tempo_s % 60);
        else snprintf(v, sizeof v, "%d", linhas[i].valor);
        fonte::desenhar(l, 454 - fonte::largura(v, 2), y + 1, 2, AMARELO, v);
    }
    f32 y = 320 + 46;
    bool assistir = partida_.estado() != PART_FIM;
    f32 x = assistir ? 166.0f : 320.0f - (24 + fonte::largura("JOGAR DE NOVO", 2)) * 0.5f;
    desenhar_botao(l, x, y, 18, BOTAO_XIS);
    fonte::desenhar_adesivo(l, x + 24, y + 2, 2, BRANCO, TINTA, 1, 1, "JOGAR DE NOVO");
    if (assistir) {
        desenhar_botao(l, 360, y, 18, BOTAO_TRIANGULO);
        fonte::desenhar_adesivo(l, 384, y + 2, 2, BRANCO, TINTA, 1, 1, "ASSISTIR");
    }
}

// ---------------- construção (Etapa 9) ----------------

grade::Slot Ilha::alvo_construcao() const {
    const Camera3P& cam = jogador_.camera();
    return grade::alvo(escolha_, jogador_.personagem().pos, cam.yaw_rad(), cam.pitch * GRAUS);
}

// ● entra e sai do modo construção; R1/L1 trocam a peça, ■ o material, R2 constrói
// (segurando, uma peça a cada 0,2 s). No modo construção não se atira nem troca de item.
void Ilha::controlar_construcao(const Controle& c, bool* bloquear) {
    Lutador& j = jogador_.lutador();
    bool pode = j.vivo && j.p.queda == NO_CHAO_NORMAL && !resultado_ && !hc_.inventario_aberto() && !mapa_cheio_;
    bool atalho = c.segurando(BT_L1) && c.segurando(BT_R1);
    if (!pode) { construindo_ = false; return; }
    if (!atalho && c.pressionou(BT_CIRCULO)) construindo_ = !construindo_;
    if (!construindo_) return;
    *bloquear = true;
    if (c.pressionou(BT_R1) && !c.segurando(BT_L1)) escolha_ = (escolha_ + 1) % grade::N_ESCOLHAS;
    if (c.pressionou(BT_L1) && !c.segurando(BT_R1)) escolha_ = (escolha_ + grade::N_ESCOLHAS - 1) % grade::N_ESCOLHAS;
    if (c.pressionou(BT_QUADRADO)) material_ = (material_ + 1) % 3;
    if (c.pressionou(BT_DIREITA)) { construindo_ = false; return; }  // ▶ picareta sai do modo
    if (c.segurando(BT_R2) && (c.pressionou(BT_R2) || passos_ >= proxima_obra_)) {
        Obras::Erro e = obras_.construir(j, material_, alvo_construcao(), passos_);
        proxima_obra_ = passos_ + 6;
        if (e != Obras::OK && c.pressionou(BT_R2)) { erro_obra_ = e; erro_obra_ate_ = passos_ + 45; }
    }
}

void Ilha::dar_kit_treino() {
    int n = obras_.config().kit_treino;
    for (int m = 0; m < 3; m++) {
        jogador_.lutador().comb.inv.por_material(obras_.tipo_material(m), n);
        for (int i = 0; i < grupo_.n_bots(); i++) grupo_.bot(i).comb.inv.por_material(obras_.tipo_material(m), n);
    }
}

void Ilha::montar_obras(Cena3D& cena) {
    const Construcoes& e = obras_.estado();
    Frustum fr = Frustum::de(cena.camera.vp);
    Vec3 cam = cena.camera.posicao;
    for (int id = obras_.n_mapa(); id < e.n(); id++) {
        const Peca& p = e.peca(id);
        if (!p.ativa) continue;
        Vec3 c = grade::centro(p.tipo, p.cel), d = c - cam;
        f32 dist = sqrtf(ponto(d, d));
        if (dist > 160.0f || fr.esfera(c, 3.0f) == 0) continue;
        Vec3 pos;
        f32 yaw;
        grade::transformacao(p.tipo, p.cel, p.rot, &pos, &yaw);
        int lod = dist < 16.0f ? 0 : (dist < 60.0f ? 1 : 2);  // LOD1 antes das peças do mapa (45 m): até 300 juntas
        int k = obras_.modelo(p.tipo, p.material, lod);
        if (k < 0) continue;
        Mat4 m = Mat4::translacao(pos) * Mat4::rotacao_y(yaw * GRAUS);
        if (p.obra > 0) {  // subindo: a peça cresce do chão nos primeiros 0,2 s da obra
            f32 s = fminf(1.0f, 0.35f + (1.0f - p.obra) * 4.0f);
            m = m * Mat4::escala(s);
        }
        adicionar_modelo(cena, bib_[k], nullptr, m);
    }
}

namespace {
bool na_tela(const Camera3D& cam, Vec3 p, f32* x, f32* y) {
    Vec4 c = transformar(cam.vp, p);
    if (c.w < cam.perto) return false;
    *x = 320.0f + 320.0f * c.x / c.w;
    *y = 224.0f - 224.0f * c.y / c.w;
    return true;
}
void linha3d(ListaDesenho2D& l, const Camera3D& cam, Vec3 a, Vec3 b, f32 e, Cor cor) {
    f32 x0, y0, x1, y1;
    if (na_tela(cam, a, &x0, &y0) && na_tela(cam, b, &x1, &y1)) desenhar_linha(l, x0, y0, x1, y1, e, cor);
}
// Contorno da peça no slot (prévia): arestas do retângulo/rampa/pirâmide.
void contorno(ListaDesenho2D& l, const Camera3D& cam, grade::Slot s, Cor cor) {
    const f32 T = grade::T;
    Vec3 b(s.cel.x * T, s.cel.y * T, s.cel.z * T);
    Vec3 q[4];
    switch (s.tipo) {
    case grade::PAREDE_X: q[0] = b; q[1] = b + Vec3(T, 0, 0); q[2] = b + Vec3(T, T, 0); q[3] = b + Vec3(0, T, 0); break;
    case grade::PAREDE_Z: q[0] = b; q[1] = b + Vec3(0, 0, T); q[2] = b + Vec3(0, T, T); q[3] = b + Vec3(0, T, 0); break;
    case grade::RAMPA: {
        // sobe para a direção de rot (0 −Z, 1 −X, 2 +Z, 3 +X)
        static const f32 B[4][4][3] = {{{0, 0, T}, {T, 0, T}, {T, T, 0}, {0, T, 0}}, {{T, 0, 0}, {T, 0, T}, {0, T, T}, {0, T, 0}},
                                       {{0, 0, 0}, {T, 0, 0}, {T, T, T}, {0, T, T}}, {{0, 0, 0}, {0, 0, T}, {T, T, T}, {T, T, 0}}};
        for (int k = 0; k < 4; k++) q[k] = b + Vec3(B[s.rot % 4][k][0], B[s.rot % 4][k][1], B[s.rot % 4][k][2]);
        break;
    }
    default:
        q[0] = b + Vec3(0, 0.1f, 0); q[1] = b + Vec3(T, 0.1f, 0); q[2] = b + Vec3(T, 0.1f, T); q[3] = b + Vec3(0, 0.1f, T);
        break;
    }
    for (int k = 0; k < 4; k++) linha3d(l, cam, q[k], q[(k + 1) % 4], 2.5f, cor);
    if (s.tipo == grade::TETO) {
        Vec3 topo = b + Vec3(2, 1.6f, 2);
        for (int k = 0; k < 4; k++) linha3d(l, cam, q[k], topo, 2.0f, cor);
    } else {
        linha3d(l, cam, q[0], q[2], 1.5f, cor);
        linha3d(l, cam, q[1], q[3], 1.5f, cor);
    }
}
}  // namespace

// Barra de construção (build_hud.gd): as 4 peças, o material e as quantidades, a prévia.
void Ilha::hud_construcao(ListaDesenho2D& l, const Camera3D& cam) const {
    grade::Slot s = alvo_construcao();
    Obras::Erro e = obras_.pode_construir(jogador_.lutador(), material_, s);
    contorno(l, cam, s, e == Obras::OK ? rgb(0x6fd0ff, 230) : rgb(0xff6b6b, 230));
    static const char* const NOMES[4] = {"PAREDE", "PISO", "RAMPA", "TETO"};
    const f32 W = 76, H = 40, x0 = 320 - 2 * W - 6;
    for (int i = 0; i < 4; i++) {
        f32 x = x0 + i * (W + 4), y = 380;
        bool sel = i == escolha_;
        l.retangulo(x, y, W, H, rgb(sel ? 0x2c4a7a : 0x15161c, 210));
        l.moldura(x, y, W, H, sel ? 3 : 1, sel ? AMARELO : TINTA);
        fonte::desenhar(l, x + W * 0.5f - fonte::largura(NOMES[i], 1) * 0.5f, y + 16, 1, BRANCO, NOMES[i]);
    }
    desenhar_botao(l, x0 - 22, 392, 16, BOTAO_CIRCULO);
    char t[64];
    static const char* const MAT[3] = {"MADEIRA", "PEDRA", "METAL"};
    snprintf(t, sizeof t, "%s: %d", MAT[material_], jogador_.lutador().comb.inv.materiais[obras_.tipo_material(material_)]);
    desenhar_botao(l, 230, 354, 16, BOTAO_QUADRADO);
    fonte::desenhar_adesivo(l, 252, 356, 2, BRANCO, TINTA, 1, 1, t);
    if (erro_obra_ && passos_ < erro_obra_ate_) {
        const char* m = Obras::mensagem(static_cast<Obras::Erro>(erro_obra_));
        fonte::desenhar_adesivo(l, 320 - fonte::largura(m, 2) * 0.5f, 300, 2, rgb(0xff6b6b), TINTA, 1, 1, m);
    }
}

// Materiais (madeira, pedra, metal) acima da barra, à direita.
void Ilha::hud_materiais(ListaDesenho2D& l) const {
    static const Cor CORES[3] = {rgb(0xd9a066), rgb(0xb8bcc4), rgb(0x8fd0ff)};
    static const char* const L[3] = {"MAD", "PED", "MET"};
    for (int m = 0; m < 3; m++) {
        char t[16];
        snprintf(t, sizeof t, "%s %d", L[m], jogador_.lutador().comb.inv.materiais[obras_.tipo_material(m)]);
        f32 y = 312 + m * 14;
        l.retangulo(548, y, 8, 8, CORES[m]);
        fonte::desenhar_adesivo(l, 560, y, 1, BRANCO, TINTA, 1, 0, t);
    }
}

int Ilha::construir_medida(int n) {
    Vec3 pe = jogador_.personagem().pos;
    int cx = static_cast<int>(floorf(pe.x / grade::T)), cz = static_cast<int>(floorf(pe.z / grade::T));
    int cy = static_cast<int>(floorf((pe.y + 0.3f) / grade::T));
    int feitas = 0;
    // em anéis a partir da célula do jogador, 10 × 10 a partir de 2 células à frente (−z); três
    // passadas: a peça que ainda não tinha apoio entra quando a vizinha já existe
    for (int passada = 0; passada < 3 && feitas < n; passada++)
        for (int camada = 0; camada < 4 && feitas < n; camada++)
            for (int r = 2; r <= 11 && feitas < n; r++)
                for (int dz = -r; dz <= r && feitas < n; dz++)
                    for (int dx = -r; dx <= r && feitas < n; dx++) {
                        if ((dx < 0 ? -dx : dx) != r && (dz < 0 ? -dz : dz) != r) continue;
                        if (dx < -5 || dx > 4 || dz < -11 || dz > -2) continue;
                        grade::Slot s;
                        s.cel.x = cx + dx;
                        s.cel.z = cz + dz;
                        s.cel.y = cy + (camada >= 2 ? 1 : 0);
                        s.tipo = camada == 1 || camada == 3 ? grade::PAREDE_X : grade::PISO;
                        s.rot = 0;
                        if (obras_.colocar(Jogador::ID, (dx + dz) & 1 ? 1 : 0, s, true) == Obras::OK) feitas++;
                    }
    return feitas;
}
