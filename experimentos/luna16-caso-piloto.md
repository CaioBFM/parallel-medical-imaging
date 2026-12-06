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
