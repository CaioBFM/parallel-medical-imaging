
"""Gera as figuras vetoriais e a tabela LaTeX com as métricas do Checkpoint 13."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.ticker import FuncFormatter, MaxNLocator, PercentFormatter

ENTRADAS = {
    "sintetica-128": ("128 × 128", "128²", "Sintética 128 × 128"),
    "sintetica-512": ("512 × 512", "512²", "Sintética 512 × 512"),
    "sintetica-1024": ("1024 × 1024", "1024²", "Sintética 1024 × 1024"),
    "sintetica-2048": ("2048 × 2048", "2048²", "Sintética 2048 × 2048"),
    "real-01": ("LUNA16", "LUNA16", "LUNA16 512 × 512"),
}
CORES = ("#0072B2", "#B44B17", "#007D69", "#6737A0", "#9F2752")
MARCAS = ("o", "s", "^", "D", "P")
P = (1, 2, 4, 5, 10)
REFERENCIA = "#445467"

plt.rcParams.update({
    "font.size": 8.5,
    "axes.titlesize": 9,
    "axes.labelsize": 8.5,
    "xtick.labelsize": 7.5,
    "ytick.labelsize": 7.5,
    "legend.fontsize": 7.4,
    "pdf.fonttype": 42,
})


def grafico_eixo(ax, ticks):
    ax.set_xticks(ticks)
    ax.set_xlim(ticks[0] - .4, ticks[-1] + .45)
    ax.tick_params(length=2.5, pad=2)
    ax.set_axisbelow(True)
    ax.spines[["top", "right"]].set_visible(False)
    ax.spines[["bottom", "left"]].set_color("#8D9BA8")
    ax.grid(axis="y", color="#D5DFE8", lw=.55)
    ax.yaxis.set_major_locator(MaxNLocator(nbins=4))


def tempos(r, dst):
    fig, ax = plt.subplots(2, 3, figsize=(6.25, 3.66))
    fig.subplots_adjust(left=.104, right=.975, top=.91, bottom=.129, hspace=.49, wspace=.43)
    for i, nome in enumerate(ENTRADAS):
        a = ax.flat[i]
        grafico_eixo(a, P)
        a.set_title(ENTRADAS[nome][2], loc="left", fontweight="bold", pad=5)
        seq = r[nome, 0]
        mpi = [r[nome, p] for p in P]
        a.axhline(seq["media_s"] * 1000, color=REFERENCIA, lw=1, ls="--")
        a.axhspan(1000 * seq["ic95_inferior_s"], 1000 * seq["ic95_superior_s"],
                  color=REFERENCIA, alpha=.15, lw=0)
        a.errorbar(P, [1000*v["media_s"] for v in mpi],
                   yerr=[1000*v["margem_ic95_s"] for v in mpi], color=CORES[i],
                   marker=MARCAS[i], ms=3.3, lw=1.2, capsize=2.1, elinewidth=.75)
        todos = [seq, *mpi]
        minimo = 1000*min(x["ic95_inferior_s"] for x in todos)
        maximo = 1000*max(x["ic95_superior_s"] for x in todos)
        a.set_ylim(min(0, minimo - maximo*.06), maximo*1.1)
        if minimo < 0:
            a.axhline(0, color=REFERENCIA, lw=.55)
        a.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}".replace(".", ",")))
    legenda = ax.flat[-1]
    legenda.axis("off")
    legenda.legend(handles=[
        Line2D([], [], color=REFERENCIA, lw=1.3, marker="o", ms=3, label="MPI (média e IC)"),
        Line2D([], [], color=REFERENCIA, lw=1, ls="--", label="Sequencial (média e IC)"),
    ], loc="upper left", frameon=False, borderaxespad=0)
    legenda.text(0, .35, "Escalas verticais distintas.\nO IC com 10 processos\ncruza zero na LUNA16.",
                 transform=legenda.transAxes, fontsize=7.4, color=REFERENCIA)
    fig.supxlabel("Número de processos MPI", y=.025, fontsize=8.5)
    fig.supylabel("Tempo (ms)", x=.008, fontsize=8.5)
    fig.savefig(dst / "tempos.pdf")
    plt.close(fig)


def escalabilidade(r, dst):
    fig, ax = plt.subplots(1, 3, figsize=(6.25, 2.7))
    fig.subplots_adjust(left=.098, right=.974, top=.852, bottom=.301, wspace=.49)
    for a, titulo, k, nivel in zip(ax,
        ("Speedup", "Eficiência", "Karp–Flatt"),
        ("speedup", "eficiencia", "karp_flatt"), (None, 1, 0)
    ):
        ticks = P[1:] if k == "karp_flatt" else P
        grafico_eixo(a, ticks)
        a.set_title(titulo, loc="left", fontweight="bold", pad=6)
        if nivel is None:
            a.plot(ticks, ticks, color=REFERENCIA, ls="--", lw=.75, alpha=.74)
            a.set_ylabel("Aceleração (×)")
        else:
            a.axhline(nivel, color=REFERENCIA, ls="--", lw=.75, alpha=.74)
            a.yaxis.set_major_formatter(PercentFormatter(1,decimals=0))
        for i, (nome, (_, rotulo, _)) in enumerate(ENTRADAS.items()):
            a.plot(ticks,[r[nome,p][k] for p in ticks],color=CORES[i],marker=MARCAS[i],
                   lw=1.2,ms=3.2,ls="-." if nome=="real-01" else "-",label=rotulo)
    fig.supxlabel("Número de processos MPI", y=.164, fontsize=8.5)
    fig.legend(*ax[0].get_legend_handles_labels(),loc="lower center",
               bbox_to_anchor=(.52, .015),ncol=5,frameon=False, columnspacing=1.2,
               handlelength=1.35,handletextpad=.43)
    fig.savefig(dst / "escalabilidade.pdf")
    plt.close(fig)


def fmt(v):
    return f"{v:,.2f}".replace(",", r"\,").replace(".", "{,}")


def tabela(r, dst):
    linhas = []
    for nome, (rotulo, _, _) in ENTRADAS.items():
        p = min(P, key=lambda proc: r[nome, proc]["media_s"])
        seq, mpi = r[nome, 0], r[nome, p]
        campos = [
            rotulo.replace(" × ", r"$\times$"),
            str(p),
            "$" + f"{fmt(seq['media_s'] * 1000)} \\pm {fmt(seq['margem_ic95_s'] * 1000)}" + "$",
            "$" + f"{fmt(mpi['media_s'] * 1000)} \\pm {fmt(mpi['margem_ic95_s'] * 1000)}" + "$",
            "$" + fmt(mpi["speedup"]) + "$",
            "$" + fmt(100 * mpi["eficiencia"]) + "$",
            "$" + fmt(100 * mpi["karp_flatt"]) + "$",
        ]
        linhas.append(" & ".join(campos) + r" \\")
    tabela_tex = [
        r"\begin{tabular}{@{}lrrrrrr@{}}",
        r"\toprule",
        r"Entrada & \(p\) & \(T_{\mathrm{seq}}\) & \(T_p\) & \(S(p)\) & \(E(p)\) (\%) & \(e(p)\) (\%) \\",
        r"\midrule",
        *linhas,
        r"\bottomrule",
        r"\end{tabular}",
    ]
    (dst.parent / "tabela-resultados.tex").write_text(chr(10).join(tabela_tex) + chr(10), encoding="utf-8", newline="\n")


def main():
    pa = argparse.ArgumentParser(description=__doc__)
    pa.add_argument("csv", type=Path)
    pa.add_argument("saida", type=Path, help="diretório figuras do artigo")
    args = pa.parse_args()
    with args.csv.open(encoding="utf-8", newline="") as f:
        r = {(v["entrada"], int(v["processos_mpi"] or 0)): {
            k: float(v[k]) for k in (
                "media_s", "margem_ic95_s", "ic95_inferior_s", "ic95_superior_s",
                "speedup", "eficiencia", "karp_flatt",
            ) if v[k]
        } for v in csv.DictReader(f)}
    assert set(r) == {(e, p) for e in ENTRADAS for p in (0, *P)}
    args.saida.mkdir(parents=True, exist_ok=True)
    tempos(r, args.saida)
    escalabilidade(r, args.saida)
    tabela(r, args.saida)


if __name__ == "__main__":
    main()
