// Dados da construção (data/construcao.json do Ventania → dados/construcao.bdat, BCON).
#pragma once
#include <stdio.h>
#include <string.h>

#include "nucleo/tipos.h"

struct MaterialConstrucao { f32 vida_max, vida_inicial, tempo_s; };

struct ConfigConstrucao {
    static const int N_MATERIAIS = 3;   // madeira, pedra, metal
    f32 grade = 4, alcance = 9, dano_armas = 1;
    int custo = 10, limite_pecas = 300, desabar_por_tick = 40, kit_treino = 300;
    int coleta_arvore = 7, coleta_pedra = 6, coleta_peca_mapa = 4, bonus_destruir = 10;
    MaterialConstrucao materiais[N_MATERIAIS] = {{150, 0.15f, 1.0f}, {300, 0.15f, 1.6f}, {500, 0.15f, 2.4f}};
    bool carregar(const u8* d, u32 t, char* erro, int ne) {
        struct Cab {
            char magia[4];
            u32 versao;
            f32 grade;
            u32 custo, limite;
            f32 alcance;
            u32 desabar;
            f32 dano_armas;
            u32 arvore, pedra, peca_mapa, bonus, kit;
        };
        static_assert(sizeof(Cab) == 52, "Cab BCON");
        if (!d || t < 64 + 36 || memcmp(d, "BCON", 4) != 0) { snprintf(erro, ne, "dados da construção sem assinatura BCON"); return false; }
        Cab c;
        memcpy(&c, d, sizeof c);
        if (c.versao != 1 || c.grade != 4.0f) { snprintf(erro, ne, "dados da construção inválidos"); return false; }
        grade = c.grade; alcance = c.alcance; dano_armas = c.dano_armas;
        custo = static_cast<int>(c.custo); limite_pecas = static_cast<int>(c.limite); desabar_por_tick = static_cast<int>(c.desabar);
        kit_treino = static_cast<int>(c.kit);
        coleta_arvore = static_cast<int>(c.arvore); coleta_pedra = static_cast<int>(c.pedra);
        coleta_peca_mapa = static_cast<int>(c.peca_mapa); bonus_destruir = static_cast<int>(c.bonus);
        memcpy(materiais, d + 64, sizeof materiais);
        return true;
    }
};
