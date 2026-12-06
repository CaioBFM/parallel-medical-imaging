# Artigo no formato SBC

O arquivo `artigo-sbc.tex` usa o modelo oficial da Sociedade Brasileira de Computação. Os arquivos `sbc-template.sty` e `sbc.bst` foram preservados do [ZIP oficial da SBC](https://www.sbc.org.br/wp-content/uploads/2024/07/modelosparapublicaodeartigos.zip).

## Compilar

Abra este diretório e execute:

```bash
tectonic artigo-sbc.tex
```

As figuras vetoriais, a tabela e as referências já acompanham o fonte. A compilação também pode ser feita com `latexmk -pdf artigo-sbc.tex` em uma distribuição LaTeX com as dependências declaradas no fonte.

## Regenerar as figuras e a tabela

Com Python e Matplotlib instalados, execute neste diretório:

```bash
python scripts/gerar-figuras.py ../experimentos/checkpoint-13-metricas.csv figuras
```

No ZIP separado com as fontes do artigo, use `dados/checkpoint-13-metricas.csv` no lugar do caminho acima. Os tempos brutos e os metadados acompanham o CSV de métricas.
