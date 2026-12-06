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

A campanha usa uma máquina e um único nó MPI. Execute as três versões no mesmo ambiente para comparar os tempos. Registre o modelo da CPU, núcleos e processadores lógicos disponíveis, cache, RAM, sistema operacional, GPU, driver, versões dos compiladores e opções de compilação. Registre também a afinidade dos processos MPI e o índice da GPU.

### Ambiente disponível para o teste piloto

| Componente | Inventário local |
| --- | --- |
| Sistema | Windows 11, build 26300.9974, x86-64 |
| CPU | AMD Ryzen 5 3600. Cinco núcleos e dez processadores lógicos visíveis ao processo |
| Cache visível | L1 de 320 KiB, L2 de 2.560 KiB e L3 de 32 MiB, em totais por nível |
| RAM visível | 31,89 GiB |
| GPU detectada | AMD Radeon RX 5500 XT |

O teste local usa GCC 16.2.0, Microsoft MPI e OpenACC no host. A campanha em GPU está configurada para uma NVIDIA compatível e precisa ser confirmada no ambiente que executará as medições.

### Compilação da campanha em GPU

Em Linux, com GCC, MPI e NVIDIA HPC SDK disponíveis, use o mesmo nível de otimização e desabilite a contração de operações em FMA. O relatório de compilação do OpenACC lista as regiões aceleradas. [Guia OpenACC do NVIDIA HPC SDK](https://docs.nvidia.com/hpc-sdk/compilers/openacc-gs/index.html)

```bash
make -B sequencial mpi openacc \
  CXXFLAGS='-std=c++17 -Wall -Wextra -pedantic -O2 -ffp-contract=off' \
  ACCCXX=nvc++ ACCFLAGS='-std=c++17 -O2 -Mnofma -acc=gpu -Minfo=accel'
```

### Entradas e configurações

- Use sintéticas quadradas de lados 128, 512, 1024 e 2048, com os três círculos do exemplo de 128 pixels redimensionados proporcionalmente. Inclua a mesma fatia real LUNA16 de 512 × 512 em todas as versões por meio de `--imagem-real`.
- Para MPI, use `p = 1, 2, 4` e acrescente os limites de núcleos físicos e processadores lógicos disponíveis na máquina de teste quando forem distintos. Registre o mapeamento efetivo e mantenha um processo por núcleo quando `p` couber nos núcleos disponíveis. Use `--mpi-arg=VALOR` para informar ao lançador as opções de afinidade escolhidas.
- Para OpenACC em GPU, use uma GPU por execução. O índice padrão é 0 e pode ser alterado com `--indice-gpu`. O executável testa `acc_on_device` dentro de uma região OpenACC antes do cronômetro. O script exige a confirmação em cada execução marcada como GPU. [Rotina `acc_on_device` do GNU libgomp](https://gcc.gnu.org/onlinedocs/libgomp/acc_005fon_005fdevice.html)

### Coleta

O script executa um aquecimento descartado por entrada e configuração e depois coleta dez execuções independentes por padrão. Cada medição inicia um processo novo. A matriz é percorrida sequencialmente, com ordem embaralhada por repetição usando semente fixa. Use uma pasta nova para cada coleta.

O tempo em segundos inclui as convoluções, a sincronização durante o cálculo e a detecção de candidatos. No MPI, a barreira inicial ocorre antes da medição, e o tempo registrado é o maior entre os tempos dos processos. No OpenACC, as transferências das respostas e da entrada no processamento são medidas. A leitura do arquivo, a distribuição inicial no MPI, a verificação da GPU e a impressão dos resultados ficam fora do intervalo.

```bash
python3 scripts/benchmark.py --saida ../resultados-campanha-01 \
  --imagem-real /caminho/para/luna16-fatia-piloto.pgm \
  --processos 1 2 4 --repeticoes 10 \
  --compilacao 'GCC -O2 -ffp-contract=off; nvc++ -O2 -Mnofma -acc=gpu -Minfo=accel'
```

Ajuste a lista de processos ao inventário da máquina de teste. Para conferir o fluxo em um ambiente sem GPU configurada, use `--openacc cpu --repeticoes 2 --tamanhos 128` e uma pasta de saída própria.

`medicoes.csv` contém uma linha por execução, com entrada, SHA-256, dimensões, implementação, dispositivo, número de processos MPI ou índice da GPU, repetição e tempo em segundos. `metadados.json` reúne o inventário, a matriz, os hashes dos binários e o estado da coleta. Uma coleta interrompida pode conter linhas parciais e deve permanecer identificada como tal. Calcule as estatísticas a partir dos tempos brutos no Checkpoint 13.


## Andamento do projeto

**10 de 15 checkpoints concluídos.** O Checkpoint 11 está em andamento. A prioridade é confirmar a execução do OpenACC na máquina NVIDIA que será usada na campanha formal.

### O que fizemos

- [x] **Checkpoints 1 a 8.** O planejamento inicial registrava essas etapas como concluídas. O repositório já tinha versões sequencial, MPI e OpenACC para imagens sintéticas.
- [x] **Checkpoint 9 — Imagens reais.** Selecionamos a LUNA16, integramos a leitura de PGM P2 nas três versões e conferimos a equivalência das saídas na fatia piloto. Avaliamos 66 combinações de sigmas e limiar em 14 fatias de sete séries e geramos três comparativos visuais. Os valores padrão foram mantidos após a verificação em séries reservadas.
- [x] **Checkpoint 10 — Revisão e otimização.** Aplicamos a Gaussiana separável, reduzimos a comunicação MPI e mantivemos os intermediários do OpenACC no dispositivo entre escalas. Comparamos os tempos antes e depois e verificamos os sete mapas LoG da fatia piloto entre sequencial, MPI e OpenACC em CPU.
- [x] **Checkpoint 11 — Preparação experimental.** Registramos o hardware local, definimos as entradas e opções de compilação, automatizamos as execuções e padronizamos o CSV e os metadados. Validamos o fluxo com 16 medições piloto em CPU e a interrupção da coleta quando o modo GPU não é confirmado.

### O que falta

- [ ] **Checkpoint 11 — Confirmar a GPU.** Compilar e executar o OpenACC na máquina NVIDIA da campanha. Confirmar o processamento na GPU e registrar modelo, memória, driver, compiladores e afinidade dos processos MPI no ambiente definitivo.
- [ ] **Checkpoint 12 — Executar a campanha.** Fazer o piloto no ambiente definitivo, corrigir inconsistências e coletar dez execuções independentes por configuração para sequencial, MPI e OpenACC em GPU. Consolidar os tempos brutos.
- [ ] **Checkpoint 13 — Analisar os resultados.** Calcular média, IC de 95%, *speedup*, eficiência e Karp–Flatt quando aplicáveis. Gerar gráficos e tabelas e discutir escalabilidade, gargalos e custos de comunicação.
- [ ] **Checkpoint 14 — Escrever o artigo SBC.** Selecionar referências, configurar o modelo LaTeX, escrever e revisar introdução, referencial, metodologia, resultados, discussão e conclusão. Declarar o uso de IA.
- [ ] **Checkpoint 15 — Entregar e apresentar.** Testar uma compilação a partir de um clone limpo, revisar o repositório, preparar os slides com declaração de uso de IA, distribuir a apresentação e ensaiar a arguição. Preparar e enviar o ZIP `Aluno1Aluno2Aluno3.zip`.

### Evidências dos pilotos

- **Checkpoint 9.** [Caso e origem](experimentos/luna16-caso-piloto.md), [PGM de entrada](experimentos/luna16-fatia-piloto.pgm), [fatia anotada](experimentos/luna16-fatia-anotada.png), [grade de calibração](experimentos/luna16-grade-calibracao.csv) e [resultados por fatia](experimentos/luna16-calibracao-por-fatia.csv). Comparativos das séries [03](experimentos/luna16-serie-03-comparativo.png), [05](experimentos/luna16-serie-05-comparativo.png) e [07](experimentos/luna16-serie-07-comparativo.png). As figuras e tabelas documentam a implementação anterior à otimização do Checkpoint 10.
- **Checkpoint 10.** [Tempos antes e depois da otimização](experimentos/checkpoint-10-tempos-piloto.csv), com cinco repetições por versão na fatia piloto, GCC 16.2.0, `-O2` e `-ffp-contract=off`, no ambiente local.
- **Checkpoint 11.** [Tempos da validação do script em CPU](experimentos/checkpoint-11-piloto-cpu.csv), [metadados](experimentos/checkpoint-11-piloto-metadados.json) e [entrada sintética usada](experimentos/piloto-sintetica-128.pgm).

As fatias e imagens derivadas foram preparadas a partir da LUNA16, versão 3, disponibilizada por Bram van Ginneken e Colin Jacobs sob CC BY 4.0. O preparo extraiu fatias axiais e aplicou a janela de −1000 a +400 HU. As imagens anotadas acrescentam as referências e as posições calculadas pelo LoG. [Publicação e licença da LUNA16](https://doi.org/10.5281/zenodo.3723295)


## Contexto acadêmico

Trabalho da disciplina de Programação Paralela e Concorrente da Universidade Federal de Lavras (UFLA).

## Autores

- Caio
- Diego Oliveira
- Guilherme Lirio Miranda
