# Processamento Paralelo de Imagens Médicas

Este projeto explora o processamento paralelo de imagens médicas para identificar regiões candidatas a anormalidades. A solução aplica o filtro Laplaciano da Gaussiana (LoG) em múltiplas escalas. As três versões aceitam imagens externas em formato PGM.

## Tecnologias

- C++17
- MPI
- OpenACC

## Compilação e execução

Compile cada implementação com o respectivo alvo do Makefile:

```bash
make sequencial
make mpi
make openacc
```

Execute os programas:

```bash
./log-sequencial
mpirun -np 4 ./log-mpi
./log-openacc
```

O programa MPI pode ser executado com outro número de processos, alterando `-np 4`. O alvo OpenACC é compilado com `-fopenacc`; a execução depende do suporte disponível no compilador e no ambiente.

Para processar o mesmo arquivo externo nas três versões:

```bash
./log-sequencial "/caminho/para/luna16-fatia-piloto.pgm"
mpirun -np 4 ./log-mpi "/caminho/para/luna16-fatia-piloto.pgm"
./log-openacc "/caminho/para/luna16-fatia-piloto.pgm"
```

A entrada deve ser um PGM em texto (P2). As dimensões vêm do arquivo e as
intensidades são convertidas para a faixa de 0 a 255. No MPI, o processo 0 lê
o arquivo e distribui a imagem aos demais. A leitura e a distribuição inicial
ocorrem antes da medição do tempo. Sem argumento, cada versão usa a imagem
sintética de 128 × 128.

## Teste curto de equivalência em CPU

Com Python 3, GCC com OpenACC e um ambiente MPI no `PATH`, execute:

```bash
python3 tests/equivalencia.py
```

O teste compila em uma pasta temporária com `-O2 -ffp-contract=off` e compara bit a bit
os sete mapas LoG e os campos dos candidatos. Usa imagens retangulares de 79 × 61
com quatro processos e de 17 × 3 com cinco processos. Os casos cobrem divisão com
resto e processos sem linhas. O OpenACC é forçado a executar em CPU.
Use `CXX`, `MPICXX` e `MPIEXEC` para indicar outras ferramentas compatíveis e
`MPIEXEC_FLAGS` para passar opções ao lançador.

## Implementação do filtro

A suavização gaussiana usa dois passes unidimensionais, horizontal e vertical,
com os mesmos pesos normalizados. Para um kernel de lado `k`, o número de
termos da suavização por pixel passa de `k²` para `2k`. O Laplaciano de quatro
vizinhos e a normalização por escala vêm depois. Nas bordas, cada passe replica
o pixel mais próximo.

No MPI, cada processo calcula sua faixa e as linhas vizinhas necessárias a
partir da imagem inicial. Um `MPI_Gatherv` por escala reúne as respostas no
processo 0, que detecta os candidatos. No OpenACC, a imagem e os intermediários
são mantidos no dispositivo durante todo o processamento. A CPU recebe a
resposta final de cada escala para a detecção.

A ordem das somas nos dois passes pode alterar o arredondamento em ponto
flutuante. Máximos quase empatados e respostas próximas do limiar podem
resultar em diferenças em relação à convolução 2D.

## Protocolo experimental

A campanha será executada em CPU, com a versão sequencial como referência e MPI para avaliar desempenho e escalabilidade. Todas as medições serão feitas na mesma máquina e em um único nó. O OpenACC em CPU está disponível como comparação opcional em uma coleta separada.

### Máquina da campanha

| Componente | Ambiente de teste |
| --- | --- |
| Sistema | Windows 11, build 26300.9974, x86-64 |
| CPU | AMD Ryzen 5 3600. Cinco núcleos e dez processadores lógicos visíveis às execuções |
| Cache visível | L1 de 320 KiB, L2 de 2.560 KiB e L3 de 32 MiB, em totais por nível |
| RAM visível | 31,89 GiB |
| Compilador e MPI | GCC 16.2.0 e Microsoft MPI 10.1.1 |

### Compilação e configurações

Use C++17, `-O2` e `-ffp-contract=off` nas duas versões. Em um ambiente com `g++`, `mpic++` e `make`, a compilação equivalente é:

```bash
make -B sequencial mpi CXXFLAGS='-std=c++17 -Wall -Wextra -pedantic -O2 -ffp-contract=off'
```

No ambiente Windows validado, compile `src/sequencial.cpp` e `src/mpi.cpp` com as mesmas opções. Para o MPI, use `mpi.h` e `msmpi.lib` do SDK do Microsoft MPI. Disponibilize o runtime e indique a pasta com `log-sequencial.exe` e `log-mpi.exe` em `--bin-dir`.

- Use imagens sintéticas quadradas de lados **128, 512, 1024 e 2048** e a mesma [fatia real LUNA16 de 512 × 512](experimentos/luna16-fatia-piloto.pgm) em cada configuração. As sintéticas têm os três círculos do exemplo de 128 pixels redimensionados proporcionalmente.
- Para MPI, use **1, 2, 4, 5 e 10 processos**. `p = 5` usa os cinco núcleos visíveis e `p = 10` inclui os processadores lógicos. No Microsoft MPI, use `-affinity_layout spr:P:L` para distribuir os processos pelos núcleos físicos e fixar cada processo em um processador lógico. A afinidade foi conferida no piloto com cinco e dez processos.
- Caso o grupo queira apresentar o OpenACC em CPU, compile `make -B openacc` com as mesmas opções e use `--openacc cpu` em uma pasta de resultados separada. Identifique o dispositivo como CPU e apresente essa comparação separadamente da escalabilidade MPI.

### Coleta

O script executa um aquecimento descartado por entrada e configuração e depois coleta dez execuções independentes. Cada medição inicia um processo novo. A matriz é percorrida sequencialmente, com ordem embaralhada por repetição usando semente fixa. Use uma pasta nova para a campanha.

O tempo em segundos inclui o cálculo do LoG e a detecção de candidatos. No MPI, o cronômetro começa após a barreira inicial e o resultado é o maior tempo entre os processos, incluindo a comunicação durante o cálculo. A leitura da imagem, a distribuição inicial e a impressão dos resultados ficam fora do intervalo.

Exemplo para a máquina da campanha com Microsoft MPI no `PATH`:

```powershell
$build = 'C:\caminho\para\os\executaveis'
python scripts/benchmark.py --saida ../resultados-campanha-cpu --bin-dir $build --imagem-real experimentos/luna16-fatia-piloto.pgm --processos 1 2 4 5 10 --repeticoes 10 --mpi-arg=-affinity_layout --mpi-arg=spr:P:L --compilacao 'GCC 16.2.0 -O2 -ffp-contract=off; MS-MPI 10.1.1'
```

`medicoes.csv` contém uma linha por execução, com entrada, SHA-256, dimensões, implementação, dispositivo, número de processos MPI, repetição e tempo em segundos. `metadados.json` reúne o inventário, a matriz, os hashes dos binários e o estado da coleta. Uma coleta interrompida pode conter linhas parciais. Calcule as estatísticas a partir dos tempos brutos no Checkpoint 13.

## Andamento do projeto

**Checkpoints 1 a 14 concluídos.** Os materiais do checkpoint 15 estão preparados. O envio do ZIP e a apresentação oral ficam a cargo do grupo.

### O que fizemos

- [x] **Checkpoints 1 a 8.** O planejamento inicial registrava essas etapas como concluídas. O repositório já tinha versões sequencial, MPI e OpenACC para imagens sintéticas.
- [x] **Checkpoint 9 — Imagens reais.** Selecionamos a LUNA16, integramos a leitura de PGM P2 nas três versões e conferimos a equivalência das saídas na fatia piloto. Avaliamos 66 combinações de sigmas e limiar em 14 fatias de sete séries e geramos três comparativos visuais. Os valores padrão foram mantidos na campanha de desempenho. Os resultados da verificação reservada e os limites de reprodução estão descritos no [registro do piloto](experimentos/luna16-caso-piloto.md#calibração-histórica).
- [x] **Checkpoint 10 — Revisão e otimização.** Aplicamos a Gaussiana separável, reduzimos a comunicação MPI e mantivemos os intermediários do OpenACC no dispositivo entre escalas. Comparamos os tempos antes e depois e verificamos os sete mapas LoG da fatia piloto entre sequencial, MPI e OpenACC em CPU.
- [x] **Checkpoint 11 — Metodologia experimental.** Definimos a campanha em CPU com sequencial e MPI, fixamos entradas, opções de compilação e afinidade e validamos a matriz de medição. O script registra os tempos brutos e os metadados do ambiente.
- [x] **Checkpoint 12 — Execução da campanha.** Coletamos e conferimos 300 medições em CPU, com dez repetições independentes por combinação de entrada e configuração.
- [x] **Checkpoint 13 — Análise dos resultados.** Calculamos média, IC de 95%, *speedup*, eficiência e Karp–Flatt, geramos gráficos e avaliamos escalabilidade, variabilidade e custos da paralelização.
- [x] **Checkpoint 14 — Artigo SBC.** Redigimos as seis seções, inserimos os resultados da campanha, verificamos as referências e compilamos o PDF com a declaração de uso de IA.
- [x] **Checkpoint 15 — Preparação.** Compilamos as três versões a partir de um clone limpo no Windows com GCC 16.2 e Microsoft MPI 10.1.1. Sequencial, MPI com quatro processos e OpenACC em CPU retornaram os mesmos candidatos nas duas entradas de validação (3 na sintética e 54 na fatia LUNA16). Preparamos os slides e o ZIP com códigos, instruções e artigo em PDF e LaTeX.

### O que falta

- [ ] **Entrega.** Conferir os nomes e os e-mails institucionais dos autores e enviar o arquivo `CaioMartinsDiegoOliveiraGuilhermeLirioMiranda.zip`.
- [ ] **Apresentação oral.** Combinar a divisão, ensaiar e apresentar com os três integrantes. [Slides com a declaração de uso de IA](apresentacao/apresentacao-parallel-medical-imaging.pptx) e [roteiro para o ensaio](apresentacao/roteiro.md).

### Evidências dos pilotos

- **Checkpoint 9.** [Caso e origem](experimentos/luna16-caso-piloto.md), [PGM de entrada](experimentos/luna16-fatia-piloto.pgm), [fatia anotada](experimentos/luna16-fatia-anotada.png), [grade de calibração](experimentos/luna16-grade-calibracao.csv) e [resultados por fatia](experimentos/luna16-calibracao-por-fatia.csv). Comparativos das séries [03](experimentos/luna16-serie-03-comparativo.png), [05](experimentos/luna16-serie-05-comparativo.png) e [07](experimentos/luna16-serie-07-comparativo.png). As figuras e tabelas documentam a implementação anterior à otimização do Checkpoint 10.
- **Checkpoint 10.** [Tempos antes e depois da otimização](experimentos/checkpoint-10-tempos-piloto.csv), com cinco repetições por versão na fatia piloto, GCC 16.2.0, `-O2` e `-ffp-contract=off`, no ambiente local.
- **Checkpoint 11.** [Piloto da matriz formal em CPU](experimentos/checkpoint-11-matriz-cpu-piloto.csv) e [metadados](experimentos/checkpoint-11-matriz-cpu-metadados.json), com uma medição por entrada e configuração.
- **Checkpoint 12.** [Tempos brutos da campanha em CPU](experimentos/checkpoint-12-tempos-brutos.csv) e [metadados](experimentos/checkpoint-12-metadados.json), com dez repetições por combinação.
- **Checkpoint 13.** [Análise dos resultados](experimentos/checkpoint-13-analise.md), [tabela de métricas](experimentos/checkpoint-13-metricas.csv), [tempos com IC de 95%](experimentos/checkpoint-13-tempos-e-ic.png) e [gráficos de escalabilidade](experimentos/checkpoint-13-escalabilidade.png).
- **Checkpoint 14.** [Artigo no formato SBC](artigo/artigo-sbc.pdf) e [fontes LaTeX](artigo/).

As fatias e imagens derivadas foram preparadas a partir da LUNA16, versão 3, disponibilizada por Bram van Ginneken e Colin Jacobs sob CC BY 4.0. O preparo extraiu fatias axiais e aplicou a janela de −1000 a +400 HU. As imagens anotadas acrescentam as referências e as posições calculadas pelo LoG. [Publicação e licença da LUNA16](https://doi.org/10.5281/zenodo.3723295)


## Contexto acadêmico

Trabalho da disciplina de Programação Paralela e Concorrente da Universidade Federal de Lavras (UFLA).

## Autores

- Caio Martins
- Diego Oliveira
- Guilherme Lirio Miranda
