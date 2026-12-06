
"""Calcula as métricas de uma campanha sequencial/MPI e gera figuras do LoG."""

import argparse
import csv
from dataclasses import dataclass
import math
from pathlib import Path
from statistics import fmean, stdev

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.ticker import FuncFormatter, MaxNLocator, PercentFormatter

N_REPETICOES = 10
T_CRITICO_95 = 2.262
CORES = ("#0072B2", "#C65418", "#00806B", "#7538AD", "#A12854")
MARCADORES = ("o", "s", "^", "D", "P")
TEXTO = "#14283D"
CINZA = "#526278"
GRADE = "#DCE4EC"


@dataclass(frozen=True)
class Entrada:
    nome: str
    tipo: str
    largura: int
    altura: int
    sha256: str

    @property
    def rotulo(self):
        tipo = "LUNA16" if self.nome == "real-01" else (
            "Sintética" if self.tipo == "sintetica" else self.nome
        )
        return f"{tipo} {self.largura} × {self.altura}"


@dataclass(frozen=True)
class Resultado:
    media: float
    desvio: float
    margem_ic: float
    speedup: float | None = None
    eficiencia: float | None = None
    karp_flatt: float | None = None


def ler_campanha(caminho):
    entradas = {}
    grupos = {}
    with caminho.open(encoding="utf-8-sig", newline="") as arquivo:
        for linha, row in enumerate(csv.DictReader(arquivo), 2):
            nome = row["entrada"]
            entrada = Entrada(nome, row["tipo_entrada"], int(row["largura"]),
                              int(row["altura"]), row["sha256_entrada"])
            if entradas.setdefault(nome, entrada) != entrada:
                raise ValueError(f"Metadados divergentes para {nome} na linha {linha}")
            impl = row["implementacao"]
            if row["dispositivo"] != "cpu" or impl not in ("sequencial", "mpi"):
                raise ValueError(f"Implementação ou dispositivo fora da campanha na linha {linha}")
            p = int(row["processos_mpi"]) if impl == "mpi" else 0
            if (impl == "mpi" and p < 1) or (impl == "sequencial" and row["processos_mpi"]):
                raise ValueError(f"Quantidade de processos incoerente na linha {linha}")
            repeticao, tempo = int(row["repeticao"]), float(row["tempo_s"])
            tempos = grupos.setdefault((nome, p), {})
            if repeticao in tempos or not math.isfinite(tempo) or tempo <= 0:
                raise ValueError(f"Repetição duplicada ou tempo inválido na linha {linha}")
            tempos[repeticao] = tempo

    processos = sorted({p for _, p in grupos if p > 0})
    if not entradas or not processos:
        raise ValueError("A campanha deve ter medições do sequencial e do MPI")
    esperado = set(range(1, N_REPETICOES + 1))
    for nome in entradas:
        for p in (0, *processos):
            if grupos.get((nome, p), {}).keys() != esperado:
                raise ValueError(f"Esperadas {N_REPETICOES} repetições para {nome}, configuração {p}")

    ordem = sorted(entradas.values(), key=lambda e: (
        e.tipo != "sintetica", e.largura * e.altura, e.nome
    ))
    return ordem, processos, grupos


def calcular(entradas, processos, grupos):
    resultados = {}
    for e in entradas:
        media_seq = fmean(grupos[e.nome, 0].values())
        for p in (0, *processos):
            tempos = grupos[e.nome, p].values()
            media = fmean(tempos)
            desvio = stdev(tempos)
            margem = T_CRITICO_95 * desvio / math.sqrt(N_REPETICOES)
            speedup = media_seq / media if p else None
            eficiencia = speedup / p if p else None
            karp = (1 / speedup - 1 / p) / (1 - 1 / p) if p > 1 else None
            resultados[e.nome, p] = Resultado(media, desvio, margem, speedup, eficiencia, karp)
    return resultados


def gravar_tabela(caminho, entradas, processos, resultados):
    colunas = [
        "entrada", "tipo_entrada", "largura", "altura", "implementacao", "processos_mpi",
        "repeticoes", "media_s", "desvio_padrao_s", "margem_ic95_s", "ic95_inferior_s",
        "ic95_superior_s", "speedup", "eficiencia", "karp_flatt",
    ]
    with caminho.open("w", encoding="utf-8", newline="") as arquivo:
        writer = csv.writer(arquivo, lineterminator="\n")
        writer.writerow(colunas)
        for e in entradas:
            for p in (0, *processos):
                r = resultados[e.nome, p]
                writer.writerow([
                    e.nome, e.tipo, e.largura, e.altura, "mpi" if p else "sequencial", p or None,
                    N_REPETICOES, r.media, r.desvio, r.margem_ic, r.media - r.margem_ic,
                    r.media + r.margem_ic, r.speedup, r.eficiencia, r.karp_flatt,
                ])


def estilo_eixo(eixo, processos):
    eixo.set_xticks(processos)
    eixo.set_xlim(processos[0] - 0.35, processos[-1] + 0.35)
    eixo.tick_params(axis="both", labelsize=9, colors=CINZA, length=3)
    eixo.spines[["top", "right"]].set_visible(False)
    eixo.spines[["left", "bottom"]].set_color(GRADE)
    eixo.set_axisbelow(True)
    eixo.grid(axis="y", color=GRADE, linewidth=0.75)


def grafico_tempos(caminho, entradas, processos, resultados):
    colunas = min(3, len(entradas))
    linhas = math.ceil(len(entradas) / colunas)
    fig, eixos = plt.subplots(linhas, colunas, squeeze=False, figsize=(4.35 * colunas, 3.18 * linhas + 1.45))
    fig.subplots_adjust(left=.082, right=.966, top=.773, bottom=.125, hspace=.46, wspace=.34)
    fig.text(.082, .951, "Tempo de execução do filtro LoG", fontsize=24, fontweight="bold", color=TEXTO, va="top")
    fig.text(.082, .884, "Média de 10 execuções em CPU. Cada painel tem sua própria escala em milissegundos.",
             fontsize=11, color=CINZA)
    fig.legend(handles=[
        Line2D([], [], color=CINZA, marker="o", lw=1.7, label="MPI (IC 95% nas barras)"),
        Line2D([], [], color=CINZA, lw=1.4, linestyle="--", label="Sequencial (IC 95% na faixa)"),
    ], loc="upper left", bbox_to_anchor=(.076, .86), ncol=2, frameon=False, fontsize=9.5)

    cruza_zero = []
    for i, (e, eixo) in enumerate(zip(entradas, eixos.flat)):
        cor = CORES[i % len(CORES)]
        marcador = MARCADORES[i % len(MARCADORES)]
        estilo_eixo(eixo, processos)
        eixo.set_title(e.rotulo, loc="left", color=TEXTO, fontsize=11, fontweight="bold", pad=9)
        eixo.set_ylabel("Tempo (ms)", color=CINZA, fontsize=9)
        ref = resultados[e.nome, 0]
        mpi = [resultados[e.nome, p] for p in processos]
        eixo.axhspan(1000*(ref.media-ref.margem_ic), 1000*(ref.media+ref.margem_ic),
                     color=CINZA, alpha=.13, linewidth=0)
        eixo.axhline(1000*ref.media, color=CINZA, lw=1.4, linestyle="--")
        eixo.errorbar(processos, [1000*r.media for r in mpi], yerr=[1000*r.margem_ic for r in mpi],
                      color=cor, marker=marcador, markersize=5.25, markeredgecolor="white",
                      markeredgewidth=.7, linewidth=1.9, elinewidth=1.15, capsize=3.5)
        inferior = min([ref.media-ref.margem_ic, *(r.media-r.margem_ic for r in mpi)]) * 1000
        superior = max([ref.media+ref.margem_ic, *(r.media+r.margem_ic for r in mpi)]) * 1000
        eixo.set_ylim(min(0, inferior - superior*.035), superior*1.12)
        eixo.yaxis.set_major_locator(MaxNLocator(nbins=5))
        eixo.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}".replace('.', ',')))
        if inferior < 0:
            cruza_zero.append(e.rotulo)
            eixo.axhline(0, color=CINZA, linewidth=.8)

    for eixo in list(eixos.flat)[len(entradas):]:
        eixo.set_visible(False)
    fig.supxlabel("Número de processos MPI", y=.062, color=TEXTO, fontsize=11)
    if cruza_zero:
        fig.text(.082, .022,
                 f"IC simétrico com limite inferior negativo em {', '.join(cruza_zero)}.",
                 fontsize=9.5, color=CINZA)
    fig.savefig(caminho, dpi=200, facecolor="white")
    plt.close(fig)


def grafico_escalabilidade(caminho, entradas, processos, resultados):
    fig, eixos = plt.subplots(1, 3, figsize=(14.2, 5.4))
    fig.subplots_adjust(left=.076, right=.970, top=.722, bottom=.244, wspace=.34)
    fig.text(.076, .94, "Escalabilidade do LoG com MPI", fontsize=24, fontweight="bold", color=TEXTO, va="top")
    fig.text(.076, .851, "Speedup e eficiência usam a média do sequencial da mesma entrada.",
             fontsize=11, color=CINZA)

    paineis = (("Speedup", "speedup"), ("Eficiência", "eficiencia"), ("Karp–Flatt", "karp_flatt"))
    for eixo, (rotulo, atributo) in zip(eixos, paineis):
        ticks = [p for p in processos if p > 1] if atributo == "karp_flatt" else processos
        estilo_eixo(eixo, ticks)
        eixo.set_title(rotulo, loc="left", fontsize=12, color=TEXTO, fontweight="bold", pad=10)
        if atributo == "speedup":
            eixo.plot(processos, processos, linestyle="--", color=CINZA, linewidth=1, alpha=.65)
            eixo.set_ylabel("Aceleração (×)", fontsize=9.5, color=CINZA)
        else:
            referencia = 1 if atributo == "eficiencia" else 0
            eixo.axhline(referencia, linestyle="--", color=CINZA, linewidth=1, alpha=.65)
            eixo.yaxis.set_major_formatter(PercentFormatter(1, decimals=0))
            eixo.set_ylabel("Eficiência (%)" if atributo == "eficiencia" else "Fração experimental (%)",
                            fontsize=9.5, color=CINZA)
        eixo.yaxis.set_major_locator(MaxNLocator(nbins=5))

    for i, e in enumerate(entradas):
        cor = CORES[i % len(CORES)]
        marcador = MARCADORES[i % len(MARCADORES)]
        for eixo, (_, atributo) in zip(eixos, paineis):
            pares = [(p, getattr(resultados[e.nome, p], atributo)) for p in processos]
            validos = [(p, valor) for p, valor in pares if valor is not None]
            x, y = zip(*validos)
            eixo.plot(x, y, color=cor, marker=marcador, linestyle="-" if e.tipo == "sintetica" else "-.",
                     markersize=5.25, markeredgecolor="white", markeredgewidth=.7,
                     linewidth=1.9, label=e.rotulo)

    fig.legend(*eixos[0].get_legend_handles_labels(), loc="lower center",
               bbox_to_anchor=(.52, .071), ncol=min(5, len(entradas)), frameon=False, fontsize=9.4)
    fig.supxlabel("Número de processos MPI", y=.152, color=TEXTO, fontsize=10.5)
    fig.text(.076, .030, "Linhas cinza tracejadas indicam os valores ideais. Karp–Flatt é definido para p > 1.",
             fontsize=9.2, color=CINZA)
    fig.savefig(caminho, dpi=200, facecolor="white")
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv_bruto", type=Path)
    parser.add_argument("saida", type=Path)
    args = parser.parse_args()
    try:
        entradas, processos, grupos = ler_campanha(args.csv_bruto)
        if len(processos) < 2 or not any(p > 1 for p in processos):
            raise ValueError("A análise de escalabilidade exige pelo menos duas configurações MPI e p > 1")
        resultados = calcular(entradas, processos, grupos)
        args.saida.mkdir(parents=True, exist_ok=True)
        gravar_tabela(args.saida / "checkpoint-13-metricas.csv", entradas, processos, resultados)
        grafico_tempos(args.saida / "checkpoint-13-tempos-e-ic.png", entradas, processos, resultados)
        grafico_escalabilidade(args.saida / "checkpoint-13-escalabilidade.png", entradas, processos, resultados)
    except (KeyError, ValueError, OSError) as erro:
        parser.exit(1, f"{erro}\n")
    print(f"{len(resultados)} configurações analisadas em {args.saida}")


if __name__ == "__main__":
    main()
