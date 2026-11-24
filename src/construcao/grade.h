// Grade de construção (gameplay/build/grade.gd do Ventania): 4 m, alinhada ao
// mundo; a célula (cx, cy, cz) ocupa [cx·4, cx·4 + 4) em cada eixo. Matemática
// pura, compartilhada pela construção, pelo visual e pelos testes.
//  PAREDE_X: plano z = cz·4, de x = cx·4 a cx·4 + 4 (rot 0 ou 2)
//  PAREDE_Z: plano x = cx·4, de z = cz·4 a cz·4 + 4 (rot 1 ou 3)
//  PISO, TETO: plano y = cy·4 da célula (o teto é a pirâmide que sobe dali)
//  RAMPA: volume da célula, subindo na direção de rot (0 −Z, 1 −X, 2 +Z, 3 +X)
// Duas peças se apoiam se compartilham uma ARESTA da grade; uma peça está
// ancorada se a parte de baixo toca o chão (relevo até 0,35 m abaixo da base).
#pragma once
#include "mundo/colisao.h"

namespace grade {
enum TipoPeca { PAREDE_X = 0, PAREDE_Z = 1, PISO = 2, RAMPA = 3, TETO = 4 };
enum Escolha { ESC_PAREDE = 0, ESC_PISO = 1, ESC_RAMPA = 2, ESC_TETO = 3, N_ESCOLHAS = 4 };
const f32 T = 4.0f;

struct Celula {
    int x = 0, y = 0, z = 0;
    bool operator==(const Celula& o) const { return x == o.x && y == o.y && z == o.z; }
};
struct Slot {
    int tipo = PAREDE_X;
    Celula cel;
    int rot = 0;
};

int tipo_do_slot(int escolha, int rot);
int escolha_de(int tipo);
const char* nome_escolha(int escolha);   // "parede", "piso", "rampa", "teto"
u64 chave(int tipo, Celula c);
// Transformação do asset do kit para o slot: posição e yaw em graus (como o mapa).
void transformacao(int tipo, Celula c, int rot, Vec3* pos, f32* yaw_graus);
// Célula a partir da posição do asset (inversa de transformacao; peças do mapa).
Celula celula_da_posicao(int tipo, Vec3 pos);
Vec3 centro(int tipo, Celula c);
// As 4 arestas da grade que a peça ocupa.
void arestas(int tipo, Celula c, int rot, u64 saida[4]);
bool ancorada(int tipo, Celula c, int rot, const Relevo* relevo);
// Escolha do slot como no Ventania: parede na borda da célula para onde se olha;
// piso e rampa na célula da frente (piso sob os pés olhando para baixo); teto
// em cima da célula. Olhar bem para cima sobe um nível.
Slot alvo(int escolha, Vec3 pes, f32 yaw, f32 pitch);
}  // namespace grade
