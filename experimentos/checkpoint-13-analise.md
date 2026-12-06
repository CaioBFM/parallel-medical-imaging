# Resultados da campanha em CPU

A imagem sintética de 2048 × 2048 teve a maior aceleração observada, **4,89× com 10 processos MPI**. Em quatro das cinco entradas, a menor média ocorreu com cinco processos. Os ganhos e a dispersão variaram com o tamanho da imagem e a quantidade de processos.

## Método

A análise usa as 300 medições da campanha do Checkpoint 12, com dez execuções independentes por configuração e um aquecimento descartado. As execuções ocorreram no Ryzen 5 3600, com cinco núcleos físicos e dez processadores lógicos disponíveis. As medições são do sequencial e do MPI em CPU. [Tempos brutos](checkpoint-12-tempos-brutos.csv) · [Metadados da campanha](checkpoint-12-metadados.json)

- Tempo médio e intervalo de confiança de 95% por configuração, com desvio padrão amostral e `IC95% = média ± 2,262 × desvio padrão / √10`.
- *Speedup* `S(p) = T_seq / T_MPI(p)` e eficiência `E(p) = S(p) / p`, usando as médias da mesma entrada.
- Karp–Flatt `e(p) = (1/S(p) − 1/p) / (1 − 1/p)`, definido para `p > 1`. A tabela registra eficiência e Karp–Flatt como frações. Os gráficos exibem essas frações em porcentagem.

## Resultado por entrada

| Entrada | Sequencial, média ± margem do IC 95% (ms) | MPI, menor média observada | MPI, média ± margem do IC 95% (ms) | Speedup | Eficiência | Karp–Flatt |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Sintética 128 × 128 | 6,247 ± 0,101 | 5 processos | 3,062 ± 0,631 | 2,04× | 40,80% | 36,27% |
| Sintética 512 × 512 | 101,31 ± 2,28 | 5 processos | 30,45 ± 4,05 | 3,33× | 66,53% | 12,58% |
| Sintética 1024 × 1024 | 637,33 ± 2,29 | 5 processos | 165,23 ± 24,19 | 3,86× | 77,14% | 7,41% |
| Sintética 2048 × 2048 | 2.536,56 ± 8,79 | 10 processos | 518,60 ± 140,80 | 4,89× | 48,91% | 11,61% |
| Fatia LUNA16 512 × 512 | 101,42 ± 2,00 | 5 processos | 29,21 ± 4,89 | 3,47× | 69,44% | 11,00% |

[Tabela com as 30 configurações](checkpoint-13-metricas.csv) · [Tempos e intervalos de confiança](checkpoint-13-tempos-e-ic.png) · [Speedup, eficiência e Karp–Flatt](checkpoint-13-escalabilidade.png)

## Discussão

**Granularidade.** Com um processo, o MPI teve média entre 2,08% e 7,89% acima da versão sequencial, conforme a entrada. Na imagem de 128 × 128, quatro e cinco processos tiveram médias de 3,081 e 3,062 ms, com intervalos sobrepostos. Com dez processos, a média subiu para 4,886 ms. Nessa configuração, cada processo recebe 12 ou 13 linhas. A Gaussiana chega a raio de 27 linhas na maior escala, além da vizinhança do Laplaciano. O recálculo das linhas de borda entre faixas e a reunião dos resultados por escala ganham peso relativo quando cada processo recebe pouca computação.

**Escalabilidade e uso de núcleos lógicos.** No caso de 2048 × 2048, passar de cinco para dez processos reduziu a média em 16,24%, de 619,12 para 518,60 ms. A eficiência caiu de 81,94% para 48,91%, e os intervalos de confiança se sobrepõem. As configurações com dez processos usam os dois processadores lógicos por núcleo. O compartilhamento de recursos do núcleo, a hierarquia de cache e a largura de banda de memória são hipóteses para os ganhos menores nessa faixa. Os tempos agregados também incluem a reunião das respostas com `MPI_Gatherv` e a seleção de candidatos no processo 0. Uma atribuição quantitativa de custos exigiria medir essas etapas separadamente.

**Variabilidade em dez processos.** A fatia LUNA16 teve mediana de 30,25 ms, com uma execução de 463,48 ms na repetição 8. Com as dez observações, a média foi de 73,51 ms e o IC simétrico foi de −24,50 a 171,53 ms. O limite inferior decorre da dispersão amostral. Todos os tempos medidos foram positivos. As maiores entradas sintéticas também tiveram execuções longas com dez processos, de 566,02 ms em 1024 × 1024 e 1.073,67 ms em 2048 × 2048. A análise mantém todas as execuções previstas.

**Karp–Flatt.** De dois para dez processos, a fração experimental foi de 20,93% a 75,79% na sintética de 128 × 128 e de 6,79% a 11,61% na de 2048 × 2048. Na fatia LUNA16, passou de 11,00% com cinco processos para 69,43% com dez, acompanhando a alta da média no cenário de maior dispersão. A métrica agrega a contribuição serial e os custos da execução paralela. Ela também responde à variabilidade dos tempos usados no cálculo.

## Reprodução

Com Python 3.10 ou posterior e Matplotlib instalado, execute da raiz do repositório:

```bash
python scripts/analisar-campanha.py experimentos/checkpoint-12-tempos-brutos.csv experimentos
```

O script usa as dez observações de cada combinação, verifica repetições e gera a tabela e as duas figuras. A campanha descreve o desempenho do filtro LoG nessas cinco entradas e na máquina registrada.
