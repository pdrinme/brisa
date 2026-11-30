// Etapa 9: construção (portado de test_build_server.gd do Ventania, mais a grade,
// as peças do mapa, a navegação e os bots): regras de construção, vida que cresce,
// colisão e raio, dano por tiro e picareta, coleta, desabamento em lotes, limite de
// peças e a restauração das casas do mapa a cada partida.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "conteudo/pak.h"
#include "construcao/grade.h"
#include "jogo/ilha.h"
#include "plataforma/plataforma.h"
#include "teste.h"

namespace {
Ilha* ilha_obras() {
    alignas(64) static u8 memoria[3 * 1024 * 1024];
    static Ilha i;
    static Pacote pak;
    static bool ok = false, tentou = false;
    if (!tentou) {
        tentou = true;
        u32 t = 0;
        const u8* d = plataforma::conteudo(&t);
        char e[160];
        if (d && pak.abrir(d, t, e, sizeof e)) {
            Arena a(memoria, sizeof memoria);
            ok = i.iniciar(pak, a, e, sizeof e);
            if (!ok) printf("    ilha: %s\n", e);
        }
    }
    return ok ? &i : nullptr;
}

// O jogador num ponto plano perto da Vila (o mesmo do roteiro), com 200 de cada material.
Lutador& preparar(Ilha* il) {
    il->ativar_bots(0, 1, false, true);
    il->obras().reiniciar();
    il->ir_para(93.9f, 89.4f, 0);
    Lutador& j = il->jogador_mut().lutador();
    j.comb.iniciar(&j.rec()->itens, Jogador::ID);
    for (int m = 0; m < 3; m++) j.comb.inv.por_material(il->obras().tipo_material(m), 200);
    return j;
}

grade::Slot slot(int tipo, int x, int y, int z, int rot = 0) {
    grade::Slot s;
    s.tipo = tipo;
    s.cel.x = x;
    s.cel.y = y;
    s.cel.z = z;
    s.rot = rot;
    return s;
}

void passos(Ilha* il, int n) {
    for (int i = 0; i < n; i++) il->obras().passo(static_cast<u32>(i));
}

int mat(Ilha* il, const Lutador& j, int m) { return j.comb.inv.materiais[il->obras().tipo_material(m)]; }
}  // namespace

TESTE(construcao_dados_e_grade) {
    Ilha* il = ilha_obras();
    VERIFICA(il != nullptr);
    if (!il) return;
    const ConfigConstrucao& c = il->obras().config();
    VERIFICA(c.custo == 10 && c.limite_pecas == 300 && c.alcance == 9 && c.desabar_por_tick == 40 && c.kit_treino == 300);
    VERIFICA(c.materiais[0].vida_max == 150 && c.materiais[1].vida_max == 300 && c.materiais[2].vida_max == 500);
    VERIFICA(c.materiais[1].tempo_s == 1.6f && c.materiais[0].vida_inicial == 0.15f);
    VERIFICA(c.coleta_arvore == 7 && c.coleta_pedra == 6 && c.coleta_peca_mapa == 4 && c.bonus_destruir == 10);
    // alvo como no Ventania: parede na borda para onde se olha; piso na frente; piso sob os pés olhando para baixo
    Vec3 pe(10.5f, 0, 10.5f);  // célula (2, 0, 2)
    grade::Slot s = grade::alvo(grade::ESC_PAREDE, pe, 0, 0);
    VERIFICA(s.tipo == grade::PAREDE_X && s.cel.x == 2 && s.cel.z == 2 && s.rot == 0);
    s = grade::alvo(grade::ESC_PAREDE, pe, 3.14159f, 0);
    VERIFICA(s.tipo == grade::PAREDE_X && s.cel.z == 3 && s.rot == 2);
    s = grade::alvo(grade::ESC_PAREDE, pe, 1.5708f, 0);
    VERIFICA(s.tipo == grade::PAREDE_Z && s.cel.x == 2 && s.rot == 1);
    s = grade::alvo(grade::ESC_PISO, pe, 0, 0);
    VERIFICA(s.tipo == grade::PISO && s.cel.z == 1 && s.cel.y == 0);
    s = grade::alvo(grade::ESC_PISO, pe, 0, -0.8f);
    VERIFICA(s.tipo == grade::PISO && s.cel.z == 2);
    s = grade::alvo(grade::ESC_PAREDE, pe, 0, 0.8f);
    VERIFICA(s.cel.y == 1);  // olhando bem para cima: um nível acima
    s = grade::alvo(grade::ESC_RAMPA, pe, -1.5708f, 0);
    VERIFICA(s.tipo == grade::RAMPA && s.rot == 3 && s.cel.x == 3);
    s = grade::alvo(grade::ESC_TETO, pe, 0, 0);
    VERIFICA(s.tipo == grade::TETO && s.cel.y == 1 && s.cel.x == 2 && s.cel.z == 2);
    // arestas: parede e piso vizinhos dividem uma; a célula volta da posição do asset
    u64 a[4], b[4];
    grade::arestas(grade::PISO, grade::Celula{2, 0, 2}, 0, a);
    grade::arestas(grade::PAREDE_X, grade::Celula{2, 0, 2}, 0, b);
    int comuns = 0;
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) comuns += a[i] == b[k];
    VERIFICA(comuns == 1);
    for (int tipo = 0; tipo <= grade::TETO; tipo++) {
        Vec3 p;
        f32 yaw;
        grade::Celula c0{-7, 2, 13};
        grade::transformacao(tipo, c0, tipo == grade::PAREDE_Z ? 1 : 0, &p, &yaw);
        VERIFICA(grade::celula_da_posicao(tipo, p) == c0);
    }
}

// As 646 casas da ilha viraram peças destrutíveis (BMAP v3), cada uma com seus colisores.
TESTE(construcao_pecas_do_mapa) {
    Ilha* il = ilha_obras();
    if (!il) return;
    preparar(il);
    const Obras& o = il->obras();
    VERIFICA(o.n_mapa() == 646 && o.estado().dos_jogadores() == 0 && o.estado().ativas() == 646);
    int sem_col = 0, ancoradas = 0;
    for (int id = 0; id < o.n_mapa(); id++) {
        sem_col += o.estado().peca(id).n_col == 0;
        ancoradas += o.estado().peca(id).ancorada;
        if (o.estado().peca(id).n_col) VERIFICA(o.peca_do_colisor(o.estado().peca(id).col[0]) == id);
    }
    VERIFICA(sem_col == 0 && ancoradas > 300);
    VERIFICA(o.n_coleta() > 100);  // árvores e pedras
}

TESTE(construcao_regras) {
    Ilha* il = ilha_obras();
    if (!il) return;
    Lutador& j = preparar(il);
    Obras& o = il->obras();
    grade::Celula c = grade::alvo(grade::ESC_PISO, j.p.pos, 0, -0.8f).cel;  // sob os pés
    VERIFICA(o.construir(j, 0, slot(grade::PISO, c.x, c.y, c.z), 1) == Obras::OK);
    VERIFICA(mat(il, j, 0) == 190);
    VERIFICA(o.construir(j, 0, slot(grade::PISO, c.x, c.y, c.z), 1) == Obras::OCUPADO);
    VERIFICA(o.construir(j, 0, slot(grade::PISO, c.x, c.y + 2, c.z), 1) == Obras::SEM_APOIO);  // 8 m acima, sem tocar nada
    VERIFICA(o.construir(j, 0, slot(grade::PISO, c.x + 10, c.y, c.z), 1) == Obras::LONGE);
    j.comb.inv.materiais[o.tipo_material(2)] = 5;
    VERIFICA(o.construir(j, 2, slot(grade::PAREDE_X, c.x, c.y, c.z), 1) == Obras::SEM_MATERIAL);
    VERIFICA(o.construir(j, 0, slot(grade::PAREDE_X, c.x, c.y, c.z), 1) == Obras::OK);
    VERIFICA(o.construir(j, 0, slot(grade::PISO, c.x, c.y + 1, c.z - 1), 1) == Obras::OK);  // em cima da parede
    VERIFICA(o.construir(j, 0, slot(grade::TETO, c.x, c.y + 1, c.z), 1) == Obras::OK);       // apoiado na parede
    VERIFICA(o.estado().dos_jogadores() == 4 && j.stats.construcoes == 4 && o.construidas == 4);
}

TESTE(construcao_vida_cresce_colisao_e_raio) {
    Ilha* il = ilha_obras();
    if (!il) return;
    Lutador& j = preparar(il);
    Obras& o = il->obras();
    grade::Slot s = grade::alvo(grade::ESC_PAREDE, j.p.pos, 0, 0);
    VERIFICA(o.construir(j, 1, s, 1) == Obras::OK);  // pedra
    int id = o.estado().no_slot(s.tipo, s.cel);
    const Peca& p = o.estado().peca(id);
    VERIFICA(p.vida < 0.2f * p.vida_max && p.obra > 0.9f && p.dono == Jogador::ID);
    passos(il, static_cast<int>(1.6f * 30) + 2);
    VERIFICA(fabsf(p.vida - 300) < 0.5f && p.obra == 0);
    // a parede tem colisão e o raio sabe qual peça atingiu; o jogador não atravessa
    Vec3 c = grade::centro(s.tipo, s.cel);
    ImpactoRaio r = il->mundo().raio(Vec3(c.x, c.y + 1.5f, c.z + 2), Vec3(c.x, c.y + 1.5f, c.z - 2));  // acima do relevo
    VERIFICA(r.t < 1 && o.peca_do_colisor(r.colisor) == id);
    Personagem q = j.p;
    ComandoMovimento cm;
    cm.y = 1;
    cm.yaw = 0;
    for (int k = 0; k < 40; k++) passo_movimento(q, cm, il->mundo(), 1.0f / 30);
    VERIFICA(q.pos.z > s.cel.z * grade::T);
}

// Paredes e pisos empilhados: destruir a de baixo faz o resto desabar, em lotes por passo.
TESTE(construcao_dano_destroi_e_desaba_em_lotes) {
    Ilha* il = ilha_obras();
    if (!il) return;
    Lutador& j = preparar(il);
    Obras& o = il->obras();
    grade::Celula c = grade::alvo(grade::ESC_PISO, j.p.pos, 0, -0.8f).cel;
    VERIFICA(o.construir(j, 0, slot(grade::PISO, c.x, c.y, c.z), 1) == Obras::OK);
    for (int n = 0; n < 2; n++) {
        VERIFICA(o.colocar(Jogador::ID, 0, slot(grade::PAREDE_X, c.x, c.y + n, c.z), true) == Obras::OK);
        VERIFICA(o.colocar(Jogador::ID, 0, slot(grade::PISO, c.x, c.y + n + 1, c.z), true) == Obras::OK);
    }
    VERIFICA(o.estado().dos_jogadores() == 5);
    passos(il, 40);
    int parede = o.estado().no_slot(grade::PAREDE_X, c);
    VERIFICA(!o.danificar(parede, 100, nullptr, false, 1));  // 100 não derruba 150
    VERIFICA(o.danificar(parede, 60, nullptr, false, 1));
    VERIFICA(o.destruidas == 1 && o.estado().dos_jogadores() == 4);  // desabar não é imediato
    passos(il, 2);
    VERIFICA(o.estado().dos_jogadores() == 1 && o.desabaram == 3);  // os 3 de cima caíram; o piso do chão ficou
}

TESTE(construcao_tiro_picareta_e_coleta) {
    Ilha* il = ilha_obras();
    if (!il) return;
    Lutador& j = preparar(il);
    Obras& o = il->obras();
    // golpe de picareta numa árvore dá madeira; numa pedra, pedra (não somem)
    int arvore = -1, rocha = -1;
    for (int i = 0; i < il->mapa().n_instancias() && (arvore < 0 || rocha < 0); i++) {
        const char* n = il->mapa().modelo(il->mapa().instancia(i).modelo).nome;
        if (arvore < 0 && !strcmp(n, "pinheiro_01")) arvore = i;
        if (rocha < 0 && !strcmp(n, "pedra_01")) rocha = i;
    }
    VERIFICA(arvore >= 0 && rocha >= 0);
    // o colisor de cada uma: o mais perto da instância
    auto colisor_de = [&](int inst) {
        const InstanciaMapa& k = il->mapa().instancia(inst);
        ImpactoRaio r = il->mundo().raio(Vec3(k.x + 3, k.y + 1, k.z), Vec3(k.x, k.y + 1, k.z));
        return r.colisor;
    };
    EventosCombate ev;
    ev.golpe_mundo = true;
    ev.golpe_colisor = colisor_de(arvore);
    int madeira = mat(il, j, 0), pedra = mat(il, j, 1);
    o.processar(j, ev, 1);
    VERIFICA(mat(il, j, 0) == madeira + 7);
    ev.golpe_colisor = colisor_de(rocha);
    o.processar(j, ev, 1);
    VERIFICA(mat(il, j, 1) == pedra + 6 && j.stats.coleta == 13);
    // parede de outro jogador: a picareta tira 50 e não dá material (madeira: 3 golpes)
    grade::Slot s = grade::alvo(grade::ESC_PAREDE, j.p.pos, 0, 0);
    VERIFICA(o.colocar(7, 0, s, true) == Obras::OK);
    int id = o.estado().no_slot(s.tipo, s.cel);
    ev.golpe_colisor = o.estado().peca(id).col[0];
    madeira = mat(il, j, 0);
    for (int i = 0; i < 3; i++) o.processar(j, ev, 1);
    VERIFICA(o.estado().no_slot(s.tipo, s.cel) < 0 && mat(il, j, 0) == madeira);
    // tiros: cada projétil que para numa peça tira o dano da arma
    VERIFICA(o.colocar(7, 1, s, true) == Obras::OK);  // de novo, em pedra (300)
    id = o.estado().no_slot(s.tipo, s.cel);
    EventosCombate tiro;
    tiro.n_mundo = 1;
    tiro.mundo[0] = {o.estado().peca(id).col[0], 30, Vec3()};
    for (int i = 0; i < 9; i++) o.processar(j, tiro, 1);
    VERIFICA(o.estado().peca(id).ativa && fabsf(o.estado().peca(id).vida - 30) < 0.01f);
    o.processar(j, tiro, 1);
    VERIFICA(o.estado().no_slot(s.tipo, s.cel) < 0);
}

// Peça do mapa: a picareta coleta o material dela (+ bônus ao derrubar); some do
// desenho e da colisão, abre a passagem na navegação; a partida nova restaura.
TESTE(construcao_casas_do_mapa_destrutiveis_e_restauradas) {
    Ilha* il = ilha_obras();
    if (!il) return;
    Lutador& j = preparar(il);
    Obras& o = il->obras();
    int alvo = -1;  // uma parede de madeira do térreo, inteira
    for (int id = 0; id < o.n_mapa() && alvo < 0; id++) {
        const Peca& p = o.estado().peca(id);
        if (p.tipo == grade::PAREDE_X && p.material == 0 && p.mascara == 511 && p.ancorada) alvo = id;
    }
    VERIFICA(alvo >= 0);
    if (alvo < 0) return;
    const Peca& p = o.estado().peca(alvo);
    int inst = p.instancia, col = p.col[0];
    VERIFICA(il->mundo().ativo(col) && o.instancia_visivel(inst));
    EventosCombate ev;
    ev.golpe_mundo = true;
    ev.golpe_colisor = col;
    int madeira = mat(il, j, 0), golpes = 0;
    while (o.estado().peca(alvo).ativa && golpes < 10) { o.processar(j, ev, 1); golpes++; }
    VERIFICA(golpes == 3);                                   // 150 de vida, 50 por golpe
    VERIFICA(mat(il, j, 0) == madeira + 3 * 4 + 10);         // 4 por golpe + 10 ao derrubar
    VERIFICA(!il->mundo().ativo(col) && !o.instancia_visivel(inst) && o.destruidas >= 1);
    o.reiniciar();
    VERIFICA(o.estado().peca(alvo).ativa && il->mundo().ativo(col) && o.instancia_visivel(inst));
    VERIFICA(o.estado().peca(alvo).vida == o.estado().peca(alvo).vida_max && o.estado().dos_jogadores() == 0);
}

// A navegação dos bots: uma parede construída no térreo fecha a aresta; destruída, abre.
TESTE(construcao_navegacao_paredes) {
    Ilha* il = ilha_obras();
    if (!il) return;
    Lutador& j = preparar(il);
    Obras& o = il->obras();
    Navegacao& nav = il->navegacao();
    grade::Slot s = grade::alvo(grade::ESC_PAREDE, j.p.pos, 0, 0);
    Vec3 a = grade::centro(grade::PISO, s.cel) + Vec3(0, 0.5f, 0);               // célula do lado de cá
    Vec3 b = grade::centro(grade::PISO, grade::Celula{s.cel.x, s.cel.y, s.cel.z - 1}) + Vec3(0, 0.5f, 0);
    Navegacao::Caminho c;
    VERIFICA(nav.caminho(a, b, nullptr, 0, c) && c.n <= 2);  // vizinhas: direto
    VERIFICA(o.construir(j, 0, s, 1) == Obras::OK);
    VERIFICA(nav.caminho(a, b, nullptr, 0, c) && c.n > 2);   // contorna a parede
    o.danificar(o.estado().no_slot(s.tipo, s.cel), 1000, nullptr, false, 1);
    VERIFICA(nav.caminho(a, b, nullptr, 0, c) && c.n <= 2);
}

TESTE(construcao_limite_de_pecas) {
    Ilha* il = ilha_obras();
    if (!il) return;
    preparar(il);
    Obras& o = il->obras();
    int n = il->construir_medida(400);
    VERIFICA(n == 300 && o.estado().dos_jogadores() == 300);
    VERIFICA(il->mundo().dinamicos() >= 300 && il->mundo().descartados() == 0);
    grade::Slot s = grade::alvo(grade::ESC_PISO, il->jogador().personagem().pos, 0, -0.8f);
    VERIFICA(o.colocar(Jogador::ID, 0, s, true) == Obras::LIMITE);
    o.reiniciar();
    VERIFICA(o.estado().dos_jogadores() == 0 && il->mundo().dinamicos() == 0);
    VERIFICA(il->construir_medida(300) == 300);  // os slots dos colisores são reaproveitados
    o.reiniciar();
}

// Bot Difícil levanta uma parede na direção de quem atirou (no máximo a cada 3 s).
TESTE(construcao_bot_dificil_levanta_parede) {
    Ilha* il = ilha_obras();
    if (!il) return;
    il->ativar_bots(1, 3, false, false);
    il->obras().reiniciar();
    GrupoBots& g = il->bots();
    Lutador& b = g.bot(0);
    g.cerebro(0).iniciar(&g.config().dificuldade(2), 5, &b);
    b.reposicionar(Vec3(93.9f, 0, 89.4f), 0);
    b.p.pos.y = il->mapa().relevo().altura(93.9f, 89.4f) + 0.05f;
    for (int i = 0; i < 5; i++) il->passo_sem_jogador();
    for (int m = 0; m < 3; m++) b.comb.inv.por_material(il->obras().tipo_material(m), 50);
    ContextoBots ctx;
    ctx.tick = il->passos() + 200;
    ctx.obras = &il->obras();
    g.cerebro(0).levou_dano(1, b.p.pos + Vec3(0, 0, -20), ctx);
    VERIFICA(il->obras().estado().dos_jogadores() == 1 && b.stats.construcoes == 1);
    g.cerebro(0).levou_dano(1, b.p.pos + Vec3(0, 0, -20), ctx);  // 3 s de espera
    VERIFICA(il->obras().estado().dos_jogadores() == 1);
    // o Fácil não constrói
    g.cerebro(0).iniciar(&g.config().dificuldade(0), 5, &b);
    ctx.tick += 200;
    g.cerebro(0).levou_dano(1, b.p.pos + Vec3(20, 0, 0), ctx);
    VERIFICA(il->obras().estado().dos_jogadores() == 1);
    il->obras().reiniciar();
}

// Componentes da navegação sem refazer tudo (custo no EE): uma caixa de 4 paredes isola
// a célula de dentro (rota recusada na hora); derrubar uma parede junta de novo.
TESTE(construcao_caixa_de_paredes_isola_e_junta) {
    Ilha* il = ilha_obras();
    if (!il) return;
    Lutador& j = preparar(il);
    Obras& o = il->obras();
    Navegacao& nav = il->navegacao();
    grade::Celula c = grade::alvo(grade::ESC_PISO, j.p.pos, 0, -0.8f).cel;
    VERIFICA(o.colocar(7, 0, slot(grade::PAREDE_X, c.x, c.y, c.z, 0), true) == Obras::OK);
    VERIFICA(o.colocar(7, 0, slot(grade::PAREDE_X, c.x, c.y, c.z + 1, 2), true) == Obras::OK);
    VERIFICA(o.colocar(7, 0, slot(grade::PAREDE_Z, c.x, c.y, c.z, 1), true) == Obras::OK);
    VERIFICA(o.colocar(7, 0, slot(grade::PAREDE_Z, c.x + 1, c.y, c.z, 3), true) == Obras::OK);
    Vec3 dentro = grade::centro(grade::PISO, c) + Vec3(0, 0.5f, 0), fora = dentro + Vec3(0, 0, -12);
    int no = nav.no_de(dentro);
    VERIFICA(nav.componente(no) != nav.componente(nav.no_de(fora)));
    Navegacao::Caminho cam;
    u32 exp = nav.expansoes;
    VERIFICA(!nav.caminho(dentro, fora, nullptr, 0, cam) && nav.expansoes == exp);
    o.danificar(o.estado().no_slot(grade::PAREDE_X, c), 1000, nullptr, false, 1);
    VERIFICA(nav.componente(no) == nav.componente(nav.no_de(fora)));
    VERIFICA(nav.caminho(dentro, fora, nullptr, 0, cam));
    o.reiniciar();
}
