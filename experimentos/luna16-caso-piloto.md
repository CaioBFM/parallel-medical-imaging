# Caso piloto LUNA16

Fatia axial real de 512 × 512 pixels para integrar ao detector LoG 2D. Na imagem de conferência, a cruz marca o centro anotado e o círculo representa o diâmetro informado no CSV. A marcação é uma referência de posição.

## Origem

- Base LUNA16, versão 3, licença CC BY 4.0. [Registro oficial no Zenodo](https://doi.org/10.5281/zenodo.3723295)
- Subconjunto `subset0.zip` e referência `annotations.csv`. [Documentação do LUNA16](https://luna16.grand-challenge.org/Data/)
- Série `1.3.6.1.4.1.14519.5.2.1.6279.6001.313334055029671473836954456733`
- Centro anotado em milímetros, na ordem x, y, z: `(68.05574564, 43.7031034, -266.0215516)`
- Diâmetro anotado: `12.68580657 mm`

## Reprodução da fatia

1. Abra o par `.mhd` e `.raw` da série. O cabeçalho descreve um volume de 512 × 512 × 123 amostras inteiras de 16 bits com sinal, em ordem little-endian.
2. Use a origem `(-180, -157.5, -349.5) mm` e o espaçamento `(0.703125, 0.703125, 2.5) mm`. Para esta série, a matriz de direção é a identidade, então cada índice contínuo é a diferença entre a coordenada física e a origem dividida pelo espaçamento do eixo correspondente.
3. O centro tem índices contínuos `(352.7904, 286.1555, 33.3914)`. Use a fatia de índice `33` com contagem a partir de zero, cuja coordenada z é `-267 mm`. O centro arredondado é coluna `353`, linha `286`, com origem no canto superior esquerdo.
4. Limite as intensidades à janela de −1000 a +400 HU. Mapeie linearmente esse intervalo para 0 a 255, arredonde para o inteiro mais próximo e grave em PGM P2. A conversão usa o cabeçalho MetaImage e a biblioteca padrão do Python, com a resolução original.

O CSV foi conferido pelo MD5 publicado. Os dois membros do ZIP foram obtidos do acervo oficial usando uma requisição por intervalo e passaram na verificação de CRC-32. Na conferência visual, a marcação coincidiu com uma estrutura arredondada no interior do campo pulmonar.

## Arquivos

- `luna16-fatia-piloto.pgm` contém a imagem de entrada com os pixels originais da fatia convertidos pela janela acima.
- `luna16-fatia-anotada.png` contém a imagem com a marcação de referência.

SHA-256 do PGM

```text
8aa56bb2187af3d74a5d751601c92ddd07d6d737b0e89cfe93c3ca1b5917cbf6
```

## Conferência da reprodução

Para reconstruir a entrada da campanha, use o par da série indicado acima e
confira no `.mhd` o arquivo de dados, a ordem dos eixos, a direção e o formato
antes de ler o `.raw`. Para esse volume, a fatia começa no byte
`33 × 512 × 512 × 2` do raster. Após a janela, aplique
`round((HU_limitado + 1000) * 255 / 1400)` a cada pixel. Escreva o cabeçalho
`P2`, `512 512` e `255` em linhas separadas, depois uma linha por linha de
pixels, com um espaço entre valores e quebras LF. Compare o SHA-256 com o
registro acima. Se os hashes divergirem, compare os pixels antes de investigar
diferenças na serialização. O hash do PGM versionado foi conferido na auditoria.
A extração a partir do volume original não foi reexecutada nessa auditoria.

Para executar o detector atual sobre a entrada arquivada, compile com
`make sequencial` e rode `./log-sequencial experimentos/luna16-fatia-piloto.pgm`
a partir da raiz do repositório. A auditoria obteve 54 candidatos, incluindo
`(353, 286)` com `σ = 7`. A execução usa o filtro separável atual.

## Calibração histórica

**Dados confirmados nos registros.** O piloto anterior à otimização registrou
14 fatias de sete séries, uma anotada e uma de comparação por série. Os grupos
de ajuste (quatro séries) e de verificação (três séries), os UIDs, índices
axiais, espaçamentos, hashes e referências disponíveis estão no
[CSV por fatia](luna16-calibracao-por-fatia.csv). A
[grade de ajuste](luna16-grade-calibracao.csv) registra as 66 combinações de
sigmas e limiar. O artigo registra uma tolerância de associação de 5 mm.

Para conferir os totais, agrupe o CSV por `grupo` e `configuracao` e some
`referencias_na_fatia`, `associadas_na_fatia` e
`sem_correspondencia_na_fatia`, incluindo as fatias de comparação.

| Grupo | Configuração | Referências associadas | Candidatos sem correspondência |
| --- | --- | ---: | ---: |
| Ajuste | Padrão, σ = {1, 2, 3, 4, 5, 7, 9}, limiar 80 | 3/4 | 330 |
| Ajuste | Selecionada, σ = {3, 4, 5, 7, 9}, limiar 70 | 4/4 | 169 |
| Verificação | Padrão | 0/3 | 245 |
| Verificação | Selecionada | 1/3 | 304 |

A campanha de desempenho usou a configuração padrão nas versões comparadas.
Os totais dizem respeito às fatias desse piloto.

**Informações indisponíveis.** O repositório não identifica o código ou a revisão
exata que produziu a calibração, a regra de escolha das fatias de comparação,
nem o procedimento completo de associação e desempate. Tampouco guarda os
volumes originais ou todos os PGMs derivados. Para refazer o piloto, localize
cada UID no acervo LUNA16 v3 e use os índices e o espaçamento registrados.
Confira a origem, a direção e o tipo de pixel no cabeçalho de cada série.
Compare o hash de cada PGM com o manifesto por fatia e registre a revisão do
detector e as regras de associação escolhidas. Até recuperar as regras e a
revisão históricas, o procedimento permite reconstruir o protocolo documentado,
mas não garante reproduzir integralmente os resultados das 66 combinações originais.
