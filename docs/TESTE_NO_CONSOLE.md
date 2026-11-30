# Teste no PlayStation 2 de verdade

O emulador não garante compatibilidade, então **o aceite de cada etapa precisa
deste teste**. Ele leva cerca de 15 minutos.

## 1. O que você precisa

- Um PS2 que já rode homebrew (por exemplo, com FreeMcBoot no Memory Card e uLaunchELF ou OPL).
- Um pendrive em **FAT32** e um DualShock 2 na **porta 1**.
- Opcional, para medir pelo PC: um PS2 com rede (o slim, ou o fat com adaptador de rede), um cabo de rede e o `ps2link` no console.

## 2. Arquivo

`build/ps2/brisa.elf` (cerca de 5,4 MB a partir da Etapa 3, com o conteúdo embutido). É gerado por `make`, ou você recebe pronto.

## 3. Pelo pendrive (uLaunchELF)

1. Copie `brisa.elf` para a raiz do pendrive.
2. No PS2, abra o uLaunchELF → `mass:/` → `brisa.elf`.
3. Pelo OPL: coloque o ELF na pasta `APPS/` do pendrive e abra pela aba "Aplicativos".

## 4. Pela rede (ps2link + ps2client), que mostra o log no PC

1. No console, abra o `ps2link` (ele mostra o IP).
2. No PC:

```bash
ps2client -h 192.168.0.10 execee host:brisa.elf
```

   Rode o comando dentro da pasta `build/ps2/` e troque o IP pelo que o console mostrar.
3. As linhas `BRISA: ...` aparecem no terminal do PC. A cada 600 quadros sai uma linha com o tempo de quadro.

## 5. O que conferir (e me mandar)

Na tela do Brisa:

| Verificar | Esperado |
|---|---|
| Imagem | Fundo azul-petróleo → índigo, faixas de vento passando, "BRISA" grande e branco com contorno escuro, e "PLAYSTATION 2 EDITION" em amarelo |
| Quadrado | Gira sozinho, sem tremer nem picotar |
| Controle | "CONTROLE 1: ANALÓGICO" (a luz ANALOG do controle acesa) |
| Botões | Cada botão e o direcional acendem em amarelo; os pontos dos analógicos se movem; L3 e R3 acendem ao apertar os analógicos |
| ✕ | Troca a cor do quadrado (coral → amarelo → verde-água → branco) |
| L1 / R1 | Diminui / aumenta o quadrado |
| Analógico direito | Para a direita, gira mais rápido; para a esquerda, mais devagar ou ao contrário |
| START | Aparece "PAUSADO" e tudo para; START de novo continua |
| Desconectar e reconectar o controle | "DESCONECTADO" em vermelho; ao reconectar, volta para ANALÓGICO |
| 10 minutos parado na tela | Não trava, a imagem continua e o FPS não cai |

**Me mande** uma foto da tela (com o rodapé legível) depois de 10 minutos e
estes valores do rodapé:
- QUADRO e FPS (esperado: 16,7 ms e 59,9 FPS em NTSC, ou 20,0 ms e 50,0 FPS em PAL);
- CPU e PIOR;
- MEMÓRIA LIVRE e PROGRAMA;
- a linha do vídeo;
- o modelo do console (SCPH-…), a região e como você abriu o ELF (uLaunchELF, OPL ou ps2link).

Se a tela ficar preta, se a imagem rolar ou se o controle não responder, anote
em que momento aconteceu e o que aparece.

## 6. Valores do emulador, para comparar

Medidos no Play! (sem BIOS), que **não** é uma medição de console:
- quadro de 16,7 ms (59,8 FPS);
- CPU de 1,4 a 1,6 ms;
- 28,0 MB livres;
- programa de 572 KB;
- NTSC 640×448 entrelaçado;
- módulos da ROM (XSIO2MAN+XPADMAN).

---

# Etapa 2 — Motor gráfico (benchmark no console)

Os números de desempenho **só valem se forem medidos no console**: o emulador
não reproduz a velocidade do EE, do VU1 nem do GS. Este é o teste que decide
entre os dois caminhos de renderização (BR-ADR-1).

## O que aparece

A cena de teste: chão de grama, casas de tábuas, torres de pedra, galpões de
metal, pinheiros, árvores redondas, baús azul-petróleo e amarelo e pedras, com
luz em 2 faixas (sombra azulada), Z-buffer e neblina no horizonte. Em cima fica
um painel com o caminho, os objetos, os triângulos, o quadro, a CPU, o tempo do
3D e o FPS.

## Controles

| Botão | Efeito |
|---|---|
| SELECT | Troca o caminho: **VU1** (microprograma próprio) ↔ **EE** (CPU) |
| L1 / R1 | Menos / mais objetos (níveis 1 a 7: 24 a 1.536 objetos) |
| ● | Alterna para a "carga": esferas de 1.280 triângulos (níveis 1 a 5: 4 a 48 esferas) |
| Analógico esquerdo | Gira a câmera e aproxima/afasta |
| Analógico direito (vertical) | Altura da câmera |
| START | Para a rotação automática |
| **▲** | **Benchmark automático** (cerca de 2 minutos): mede as 12 configurações em cada caminho |

## O que me mandar

1. Aperte **▲** e espere o painel mostrar "BENCHMARK (MS: QUADRO/CPU/3D)". Tire uma foto da tabela, que mostra as últimas 11 linhas.
2. Se estiver usando o **ps2link**, mande as linhas `BRISA_BENCH ...` do terminal: são as 24 medições completas.
3. Em cada caminho, confira se as imagens são iguais: casas com o lado do sol claro e o da sombra azulado, a neblina no horizonte, e nada "atravessando" (Z-buffer).
4. Anote se a imagem treme, se aparecem triângulos voando ou buracos, e em qual caminho.

## Valores do emulador (Play!), só para referência

Eles não medem o console. Ver `BRISA_ROADMAP.md`, Etapa 2.

---

# Etapa 3 — Vitrine do kit com os assets do Ventania

O ELF agora abre na **vitrine do kit**: a mesma composição da imagem da
vitrine do Ventania (`docs/art/vitrine_kit_quality.png` de lá), com os
modelos, as animações e os ícones convertidos.

| Botão | Efeito |
|---|---|
| L1 / R1 | Troca o traje do personagem da esquerda (11 trajes) |
| R2 | LOD: AUTO → 0 → 1 → 2 |
| ○ / ■ | Próxima / anterior das 16 animações |
| SELECT | Caminho VU1 ↔ EE |
| ✕ | Pausa a animação |
| START | Mostra/esconde o painel |
| ▲ | Volta a câmera para a posição da vitrine |
| L3 segurado + R3 | Alterna para a cena de benchmark da Etapa 2 |

**Conferir e me mandar:**
1. Uma foto da TV **sem o painel** (START), com a câmera na posição inicial. Ela vai ser comparada com `docs/etapa3/ventania_x_brisa_emulador.png`.
2. O painel mostra "CRC OK"? (o pacote embutido conferido no console)
3. Os 11 trajes aparecem inteiros (sem peças voando ou faltando) nos 3 LODs?
4. As animações tocam sem tremer, os ícones de baixo aparecem com transparência certa e as sombras redondas ficam sob os personagens e os baús?
5. O FPS e o "3D" do painel, nos caminhos VU1 e EE.

---

# Etapa 4 — Personagem no campo de treino

O ELF agora abre no **campo de treino do Ventania**, com o personagem jogável.
A vitrine (Etapa 3) e o benchmark (Etapa 2) continuam no ELF: **L1 + R1 +
START** alterna treino → vitrine → benchmark.

| Botão | Efeito |
|---|---|
| Analógico esquerdo | Anda (o personagem vai para onde a câmera olha) |
| Analógico direito | Gira a câmera |
| ✕ | Pula |
| L3 segurado | Corre (só para a frente) |
| R3 | Agacha / levanta |
| L2 segurado | Mira (câmera mais perto, FOV menor) |
| ◀ no direcional | Acena |
| SELECT | Troca o traje (11) |
| ▼ no direcional | Caminho de desenho VU1 ↔ EE |
| START | Mostra/esconde o painel |

**Conferir e me mandar:**
1. **Subir a torre de pedra** (em frente ao ponto inicial, um pouco à esquerda) pelas duas rampas até o baú no alto. A subida é contínua, sem engasgar na emenda entre rampa e piso? O painel mostra Y 8,1 no alto?
2. **Pular do alto:** o personagem cai, toca a **aterrissagem pesada** e não perde vida (não há dano de queda, BR-ADR-13).
3. **Paredes:** andar contra as paredes da cabana de madeira e do galpão de metal. O personagem para sem atravessar e sem tremer, e desliza quando chega em ângulo?
4. **Agachado:** passar por baixo dos dois pisos de madeira a 1,5 m (à esquerda do ponto inicial). Em pé ele não passa; agachado passa; e embaixo deles R3 não deixa levantar.
5. **Câmera:** encostar as costas numa parede. A câmera chega perto sem entrar na parede e volta devagar ao sair?
6. **Animações:** parado, andando, correndo, agachado, pulando, caindo e acenando. Elas trocam suavemente e os pés não "patinam" demais?
7. **Desempenho:** o FPS e o "3D" do painel no alto da torre e no meio do campo, nos caminhos VU1 e EE. No emulador, o VU1 dá 59,8 FPS e 1,3–2,6 ms de 3D, e o EE dá 35 FPS e 43 ms. **Esses valores não medem o console.**
8. **Pelo ps2link:** as linhas `BRISA: quadro …` a cada 300 quadros.

Se algo atravessar, travar ou tremer, anote onde (os valores X, Y e Z do
painel) e o que você estava fazendo.

---

# Etapa 5 — A Ilha Ventania

O ELF agora abre **na ilha**, no primeiro ponto de início de partida do
Ventania. **L1 + R1 + START** alterna ilha → campo de treino (Etapa 4) →
vitrine (Etapa 3) → benchmark (Etapa 2).

Os controles são os do treino (Etapa 4), com estas mudanças:

| Botão | Efeito |
|---|---|
| ▲ no direcional | Mapa completo (com os nomes das regiões) |
| ▼ no direcional | Caminho de desenho VU1 ↔ EE |
| START | Mostra/esconde o painel |

**Conferir e me mandar.** Este é o teste que confirma a decisão do tamanho da
ilha (BR-ADR-16), então os números do painel importam:

1. **FPS e "3D" no painel**, pelo **VU1**, em cada lugar abaixo (parado, com a câmera para a frente). Anote também o número de "TRI".
   - Na **Vila Brisa**, chegando pela estrada e no cruzamento do centro. É o pior caso: no PC e no emulador, cerca de 42 mil triângulos.
   - No **alto do Mirante do Vento** (o morro do meio), girando a câmera devagar.
   - No **Porto Ferrugem** e na **Fazenda Girassol**.
2. **Andar e correr** pela ilha:
   - o personagem acompanha o chão nas subidas e descidas, sem afundar nem flutuar?
   - a câmera não entra no morro?
3. **Casas:**
   - entrar pela porta, bater numa parede, olhar pela janela (não dá para passar);
   - **subir a escada até o andar de cima** e descer de volta.
4. **Praia:** correr para o mar. O personagem para na água rasa, a poucos metros da areia.
5. **Minimapa e mapa:**
   - a seta acompanha para onde a câmera olha;
   - o nome da região aparece no painel ao entrar num POI;
   - o mapa completo (▲) mostra a ilha inteira com os 6 nomes.
6. **Visual:**
   - aparecem buracos no chão entre áreas perto e longe? Peças "piscando" (LOD) perto demais?
   - a neblina no horizonte cobre o fim do desenho?
   - uma foto da Vila e uma do Mirante.
7. **Pelo ps2link:** a linha `BRISA_ILHA carregada_us=...` (tempo de carga no console) e as linhas `BRISA: quadro ...`.

Se o FPS na Vila ficar abaixo de 30, anote o "3D" e o "TRI". A ordem do corte
já está planejada (BR-ADR-16): distâncias de LOD e de visão, depois o descarte
de faces no VU1 e, por último, a ilha compacta.

---

# Etapa 6 — Combate e inventário

O ELF continua abrindo na ilha. Os testes de combate ficam mais fáceis no
**campo de treino** (L1 + R1 + START), onde estão os 3 bonecos de treino e os
baús que reabastecem.

| Botão | Efeito |
|---|---|
| R2 | Atirar / usar o consumível / golpe da picareta (segurar: golpes seguidos) |
| L2 | Mirar |
| ■ | Recarregar |
| ▲ | Segurar perto de um baú: abrir. Tocar perto de um item: pegar (cheio: troca pelo da mão) |
| R1 / L1 | Próximo / anterior item (picareta → 1 → … → 5) |
| ▶ no direcional | Picareta |
| SELECT | Inventário (◀▶ escolher, ✕ mover, ■ largar, ▲ dividir, ● fechar) |
| L1 + R1 + SELECT | Caminho de desenho VU1 ↔ EE (antes era ▼) |
| L1 + R1 + ● | Trocar o traje (antes era SELECT) |

**Conferir e me mandar:**
1. **Baú:** segure ▲ em frente a um baú. A barra "ABRINDO O BAÚ" enche em meio segundo, a tampa abre e saem 4 itens (arma, munição, consumível, munição). A munição entra sozinha ao passar perto.
2. **Armas** (pegue as 5, nos baús e no chão):
   - a arma aparece **nas duas mãos**, sem ficar solta nem atravessar o corpo;
   - ao mirar (L2), a câmera chega perto e a mira fecha;
   - o personagem inclina o tronco para cima e para baixo com a câmera.
3. **Tiro nos bonecos:**
   - aparecem os traçantes, o número do dano (amarelo na cabeça, azul no escudo) e o marcador na mira;
   - o painel de cima mostra a vida/escudo de cada boneco;
   - uma parede no caminho segura o tiro.
4. **Recarga** (■ ou ao esvaziar o pente): a mão esquerda vai ao carregador. Na espingarda, coloca os cartuchos e puxa a bomba.
5. **Consumíveis:**
   - com escudo abaixo de 50, a célula pequena leva o frasco à boca;
   - o curativo só funciona com a vida abaixo de 75 (ainda não há como tomar dano fora do teste; anote se funciona quando houver).
6. **Picareta** (▶): segure R2 perto de um boneco. Os golpes alternam de lado, e cada um tira 20.
7. **Inventário** (SELECT): mover, largar e dividir. Confira que nada some.
8. **Desempenho:** o FPS e o "3D" do painel no campo de treino durante um tiroteio e na Vila Brisa com o loot no chão.

Anote também se algum botão não responde, ou responde em dobro.

---

# Etapa 7 — Bots

O ELF abre na ilha com **15 bots**. Eles reaparecem 4 s depois de eliminados,
e você também (ainda não é a partida Battle Royale, que vem na Etapa 8).

**Conferir e me mandar:**
1. **Comportamento:** os bots andam pela ilha, entram nas casas pelas portas, sobem e descem escadas, abrem baús (param em frente e a tampa abre) e pegam itens do chão.
2. **Combate:**
   - chegue perto de um bot armado: ele vira, mira e atira em rajadas;
   - os Fáceis erram mais e demoram a reagir, os Difíceis acertam mais;
   - ao levar tiro, a barra de vida/escudo cai, e o curativo agora funciona com vida abaixo de 75;
   - ao ser eliminado, aparece "ELIMINADO POR (nome)" e a contagem "VOLTA EM N S".
3. **Cobertura e recuo:** atire num bot com pouca vida. Ele deve recuar ou se esconder atrás de uma parede, e às vezes se curar.
4. **HUD:** o nome acima dos bots a até 30 m, "N VIVOS" abaixo do minimapa e o feed "A > B" das eliminações.
5. **Travamentos:** anote onde um bot ficar parado empurrando uma parede ou indo e voltando por mais de 5 s (a região e, se possível, X/Y/Z do painel quando você estiver lá).
6. **Desempenho:**
   - o FPS e o "CPU" do painel na Vila Brisa com bots por perto e num tiroteio;
   - se der, rode o **ELF de autoteste** pelo ps2link: no fim, as linhas `BRISA_BOTS ...` (com o jogador) e `BRISA_BOTS_PARTIDA ...` (a partida só de bots, que roda sem desenhar por uns segundos) trazem a CPU da IA medida no console. Me mande essas linhas.

**Valores do emulador** (só referência): IA de 15 bots de 0,69 a 0,77 ms por
passo com o jogador; partida só de bots com 0,33 ms por passo, pior 5,2 ms;
vencedor em 4,8 min, preso 0,00%; 15,7 MB livres no boot.

---

# Etapa 8 — Partida Battle Royale

O ELF abre direto numa **partida**: você e 15 bots. Não há lobby ainda (Etapa 10).

| Botão | Efeito |
|---|---|
| ✕ no ônibus | Saltar (com as portas abertas, sobre a ilha) |
| Analógico esquerdo no ar | Guiar a queda e o planador |
| Olhar para baixo + frente no ar | Mergulho (cai mais rápido) |
| ✕ eliminado | Assistir o próximo jogador |
| ✕ no resultado | Jogar de novo |
| ▲ no resultado | Voltar a assistir |

**Conferir e me mandar:**
1. **Contagem:** "A PARTIDA COMEÇA EM 10…" e a rota tracejada do ônibus no minimapa.
2. **Ônibus dos Ventos:** a câmera atrás do ônibus, o ônibus atravessando a ilha. Ao passar sobre a terra, aparece "✕ SALTAR". Se você não saltar, é ejetado antes de o ônibus sair da ilha.
3. **Queda:**
   - o personagem de bruços;
   - olhando para baixo e indo para a frente, ele vira de cabeça para baixo e cai mais rápido;
   - a 38 m do chão, a asa delta abre sobre a cabeça e ele plana até pousar.
4. **Tormenta:**
   - a parede roxa translúcida no horizonte;
   - no minimapa, a zona atual (roxa) e a próxima (branca);
   - "FASE 1/7 · TORMENTA FECHA EM 0:45" abaixo do minimapa;
   - fora da zona, a tela fica roxa, aparece "VOCÊ ESTÁ NA TORMENTA!" e a vida cai (o escudo não protege).
5. **Bots:** eles saltam espalhados, pousam perto das regiões e dos baús, lutam e fogem da Tormenta.
6. **Eliminado:** a câmera segue quem te eliminou, e ✕ troca. Depois de 2 s, a tela de resultado mostra a colocação, eliminações, tempo vivo, dano, baús e curas. Confira se ✕ (jogar de novo) e ▲ (assistir) funcionam.
7. **Vitória:** se você for o último, "VITÓRIA!" no resultado.
8. **Desempenho:**
   - o FPS e a "CPU" do painel em três momentos: no ônibus, planando sobre a Vila Brisa, e perto da parede da Tormenta;
   - se der, rode o ELF de autoteste pelo ps2link e me mande as linhas `BRISA_BOTS ...` e `BRISA_BR_PARTIDA ...`. A última é a partida só de bots, que roda sem desenhar por alguns segundos.

---

# Etapa 9 — Construção

O ELF continua abrindo numa partida. Para testar a construção com material à
vontade, há o treino livre (`--treino-livre=1` no ps2link), com 300 de cada
material. Na partida, colete com a picareta.

| Botão | Efeito |
|---|---|
| ● | Entrar e sair do modo construção |
| R1 / L1 (no modo construção) | Parede, piso, rampa, teto |
| ■ (no modo construção) | Trocar o material (madeira, pedra, metal) |
| R2 (no modo construção) | Construir (segurando: uma peça a cada 0,2 s) |
| ▶ | Picareta (sai do modo construção) |

**Conferir e me mandar:**
1. **Coleta:**
   - picareta numa árvore: +7 de madeira (canto direito, "MAD");
   - numa pedra: +6 de pedra;
   - numa parede de casa: +4 do material dela por golpe e +10 ao derrubar;
   - as casas voltam inteiras na partida seguinte.
2. **Prévia:**
   - no modo construção, o contorno azul mostra onde a peça vai (parede na borda para onde você olha, piso e rampa na frente, teto em cima);
   - vermelho quando não dá, com o motivo ao apertar R2.
3. **Construção:**
   - a peça sobe do chão e a vida cresce (madeira em 1 s, pedra em 1,6 s, metal em 2,4 s);
   - dá para subir pela rampa, andar no piso e se esconder atrás da parede;
   - o jogador não atravessa as peças.
4. **Destruição:** tiros e a picareta derrubam as peças. Uma parede que sustenta outras derruba as de cima em seguida (desabamento).
5. **Bots:** os bots Médios e Difíceis param para coletar madeira com a picareta, e os Difíceis levantam uma parede quando levam tiro.
6. **Resultado:** "materiais coletados" e "construções".
7. **Desempenho:**
   - o FPS e a "CPU" do painel com muitas peças à vista;
   - se der, rode o ELF de autoteste pelo ps2link e me mande a linha `BRISA_OBRAS_MEDIDA ...`: são as 300 peças do limite desenhadas juntas, medidas no console.
