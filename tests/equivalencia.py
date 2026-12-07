"""Compara bit a bit os sete mapas LoG e os candidatos em CPU."""

import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

REPO = Path(__file__).resolve().parents[1]


def comando(variavel, padrao):
    return shlex.split(os.environ.get(variavel, padrao))


def compilar(pasta):
    flags = ["-std=c++17", "-Wall", "-Wextra", "-pedantic", "-O2", "-ffp-contract=off"]
    cxx = comando("CXX", "g++")
    configuracoes = [
        ("sequencial", cxx, []),
        ("mpi", comando("MPICXX", "mpic++"), ["-DTESTE_MPI", "-DOMPI_SKIP_MPICXX"]),
        ("openacc", cxx, ["-fopenacc"]),
    ]
    for nome, compilador, opcoes in configuracoes:
        subprocess.run(
            [*compilador, *flags, *opcoes, f'-DIMPLEMENTACAO="../src/{nome}.cpp"',
             str(REPO / "tests/mapas-log.cpp"), "-o", str(pasta / nome)],
            check=True, timeout=60,
        )


def gerar_pgm(caminho, largura, altura):
    with caminho.open("w", encoding="ascii") as arquivo:
        arquivo.write(f"P2\n{largura} {altura}\n255\n")
        for y in range(altura):
            linha = [
                255 if (x - 3)**2 + (y - 3)**2 <= 9
                or (x - largura + 2)**2 + (y - altura // 2)**2 <= 16
                else (13 * x + 7 * y) % 31
                for x in range(largura)
            ]
            arquivo.write(" ".join(map(str, linha)) + "\n")


def verificar(pasta, largura, altura, processos):
    pgm = pasta / "entrada.pgm"
    gerar_pgm(pgm, largura, altura)
    ambiente = dict(os.environ, ACC_DEVICE_TYPE="host", NVCOMPILER_ACC_DEVICE_TYPE="host")
    ambiente.pop("ACC_DEVICE_NUM", None)
    ambiente.pop("NVCOMPILER_ACC_DEVICE_NUM", None)
    saida = pasta / "mapas.bin"
    mpi = [*comando("MPIEXEC", "mpiexec"), *comando("MPIEXEC_FLAGS", ""), "-n", str(processos)]

    def executar(programa, prefixo=()):
        subprocess.run([*prefixo, str(pasta / programa), str(pgm), str(saida)],
                       cwd=pasta, env=ambiente, check=True, timeout=30)
        dados = saida.read_bytes()
        saida.unlink()
        return dados

    tamanho_mapas = 7 * largura * altura * 4
    referencia = executar("sequencial")
    if len(referencia) <= tamanho_mapas:
        raise RuntimeError("A entrada de teste deve produzir mapas e candidatos")
    for nome, prefixo in (("mpi", mpi), ("openacc", ())):
        dados = executar(nome, prefixo)
        if dados[:tamanho_mapas] != referencia[:tamanho_mapas]:
            raise RuntimeError(f"{nome}: mapas LoG diferentes em {largura} × {altura}")
        if dados[tamanho_mapas:] != referencia[tamanho_mapas:]:
            raise RuntimeError(f"{nome}: candidatos diferentes em {largura} × {altura}")
    print(f"{largura} × {altura}, MPI com {processos} processos: mapas e candidatos idênticos")


if __name__ == "__main__":
    with TemporaryDirectory(prefix="log-equivalencia-") as temporario:
        pasta = Path(temporario)
        compilar(pasta)
        verificar(pasta, largura=79, altura=61, processos=4)
        verificar(pasta, largura=17, altura=3, processos=5)
