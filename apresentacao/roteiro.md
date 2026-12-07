# Roteiro para ensaio

## Divisão sugerida

| Integrante | Slides | Ponto a explicar |
| --- | --- | --- |
| Caio Martins | 1–3 | O problema em uma fatia 2D, a interpretação dos candidatos e a Gaussiana separável. |
| Diego Oliveira | 4–5 | A divisão por linhas, os halos, o papel do processo 0 e o intervalo que o cronômetro mede. |
| Guilherme Lirio Miranda | 6–8 | O ganho por tamanho de entrada, a dispersão em dez processos, os limites do experimento e a declaração de uso de IA. |

Passe o controle dos slides uma vez entre cada integrante. Treinem as perguntas abaixo em rodízio para que todos possam responder sobre o código, as métricas e as decisões do projeto.

## Perguntas para arguição

- **Por que separar a Gaussiana?** Para um kernel de lado `k`, dois passes 1D reduzem de `k²` para `2k` os termos da suavização por pixel. Os pesos são separáveis. A ordem das somas pode alterar o arredondamento perto do limiar.
- **Como foram escolhidos os parâmetros da campanha?** A campanha fixou os valores padrão. Na verificação do piloto anterior à otimização, o padrão associou 0 de 3 referências, com 245 candidatos sem correspondência. A alternativa associou 1 de 3, com 304 sem correspondência.
- **O que significa a aceleração de 4,89×?** É a razão entre as médias do sequencial e do MPI com dez processos na imagem de 2048 × 2048. Ambos já usam Gaussiana separável. Cinco processos tiveram a menor média observada em quatro entradas.
- **Para que servem os halos?** A faixa de um processo precisa de pixels vizinhos para calcular suas bordas. Cada processo usa a imagem inicial para calcular os halos localmente. O processo 0 reúne as respostas com `MPI_Gatherv` por escala e seleciona os candidatos.
- **O que o tempo MPI inclui?** O cálculo, a comunicação por escala e a detecção. O programa reporta o maior tempo entre os processos. Leitura, distribuição inicial e impressão ficam fora da medição.
- **Por que dez processos só deram a menor média na maior imagem?** As faixas ficam menores com mais processos. O recálculo dos halos e a reunião das faixas ganham peso relativo em entradas pequenas. O teste usa cinco núcleos físicos visíveis e dez processadores lógicos. A campanha não mediu cada custo separadamente.
- **Como interpretar a repetição longa na LUNA16?** Com dez processos, uma execução de 463,48 ms elevou a média a 73,51 ms, enquanto a mediana ficou em 30,25 ms. Todas as execuções continuam no CSV. Karp–Flatt reflete parcelas seriais e sobrecustos e também responde à variação dos tempos.
- **O que foi validado em OpenACC?** A execução em CPU retornou os mesmos candidatos nas imagens usadas para a verificação final. Os números de escalabilidade apresentados vêm do MPI em CPU.

## Antes do envio

- Conferir a grafia oficial e os e-mails institucionais dos três autores no artigo.
- Abrir o PDF, os slides e o ZIP. Usar o nome exigido no enunciado com os nomes conferidos.
- Confirmar a presença dos três integrantes e ensaiar a apresentação e a arguição.
