"""Executa a matriz de medições do LoG e conserva os tempos brutos."""

import argparse
import csv
from datetime import datetime, timezone
from hashlib import sha256
from itertools import product
import json
import math
import os
from pathlib import Path
import platform
import random
import re
import shutil
import subprocess
import sys

COLUNAS = (
    "entrada", "tipo_entrada", "largura", "altura", "sha256_entrada",
    "implementacao", "dispositivo", "processos_mpi", "indice_gpu",
    "repeticao", "tempo_s",
)
TEMPO = re.compile(r"^Tempo (?:total )?de execução: (\S+) (?:s|segundos)$", re.MULTILINE)
CONFIRMACAO_GPU = "Dispositivo OpenACC: GPU NVIDIA confirmada"


def inteiro_positivo(texto):
    try:
        valor = int(texto)
    except ValueError as erro:
        raise argparse.ArgumentTypeError("informe um inteiro positivo") from erro
    if valor <= 0:
        raise argparse.ArgumentTypeError("informe um inteiro positivo")
    return valor


def argumentos():
    repo = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--saida", type=Path, required=True, help="pasta nova da coleta")
    parser.add_argument("--bin-dir", type=Path, default=repo)
    parser.add_argument("--tamanhos", type=inteiro_positivo, nargs="+", default=[128, 512, 1024, 2048])
    parser.add_argument("--imagem-real", type=Path, action="append", default=[])
    parser.add_argument("--processos", type=inteiro_positivo, nargs="+", default=[1, 2, 4])
    parser.add_argument("--repeticoes", type=inteiro_positivo, default=10)
    parser.add_argument("--openacc", choices=["omitido", "cpu", "gpu"], default="omitido",
                        help="inclui OpenACC como comparação opcional (padrão: omitido)")
    parser.add_argument("--indice-gpu", type=int, default=0)
    parser.add_argument("--launcher-mpi", default="mpiexec")
    parser.add_argument("--mpi-arg", action="append", default=[], help="argumento antes de -n; use --mpi-arg=VALOR")
    parser.add_argument("--timeout", type=inteiro_positivo, default=300, help="limite por execução, em segundos")
    parser.add_argument("--compilacao", default="", help="compiladores e opções usados nos binários")
    parser.add_argument("--nota-ambiente", default="", help="inventário complementar ou afinidade")
    args = parser.parse_args()
    if args.indice_gpu < 0:
        parser.error("--indice-gpu deve ser não negativo")
    if max(args.tamanhos) > 46340:
        parser.error("o tamanho excede a quantidade de pixels suportada pelo programa")
    if len(set(args.processos)) != len(args.processos) or len(set(args.tamanhos)) != len(args.tamanhos):
        parser.error("informe tamanhos e números de processos distintos")
    return args


def gerar_sintetica(caminho, lado):
    def escalar(valor):
        return (valor * lado + 64) // 128

    circulos = [(escalar(x), escalar(y), max(1, escalar(raio)))
                for x, y, raio in ((25, 25, 3), (90, 35, 6), (65, 95, 10))]
    with caminho.open("w", encoding="ascii", newline="\n") as arquivo:
        arquivo.write(f"P2\n{lado} {lado}\n255\n")
        for y in range(lado):
            linha = ["20"] * lado
            for x_centro, y_centro, raio in circulos:
                restante = raio**2 - (y - y_centro)**2
                if restante >= 0:
                    meia_largura = math.isqrt(restante)
                    inicio = max(0, x_centro - meia_largura)
                    fim = min(lado, x_centro + meia_largura + 1)
                    linha[inicio:fim] = ["220"] * (fim - inicio)
            arquivo.write(" ".join(linha) + "\n")


def hash_arquivo(caminho):
    digest = sha256()
    with caminho.open("rb") as arquivo:
        for bloco in iter(lambda: arquivo.read(1024 * 1024), b""):
            digest.update(bloco)
    return digest.hexdigest()


def descrever_entrada(nome, tipo, caminho):
    with caminho.open("rb") as arquivo:
        tokens = (token for linha in arquivo for token in linha.split(b"#", 1)[0].split())
        try:
            formato = next(tokens)
            largura, altura = int(next(tokens)), int(next(tokens))
            maximo = int(next(tokens))
        except (StopIteration, ValueError) as erro:
            raise ValueError(f"Cabeçalho PGM inválido: {caminho}") from erro
    if formato != b"P2" or largura <= 0 or altura <= 0 or not 1 <= maximo <= 65535:
        raise ValueError(f"Esperado um PGM P2 válido: {caminho}")
    return dict(entrada=nome, tipo_entrada=tipo, largura=largura, altura=altura,
                sha256_entrada=hash_arquivo(caminho), caminho=str(caminho))


def saida_comando(*comando):
    try:
        retorno = subprocess.run(comando, capture_output=True, text=True,
                                 encoding="utf-8", errors="replace", timeout=8)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return retorno.stdout.strip() if retorno.returncode == 0 else None


def inventario(args, launcher, binarios):
    afinidade = len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else (
        getattr(os, "process_cpu_count", os.cpu_count)()
    )
    memoria = Path("/proc/meminfo")
    return {
        "sistema": platform.platform(),
        "processador": platform.processor(),
        "cpus_logicas_disponiveis": afinidade,
        "lscpu": saida_comando("lscpu"),
        "meminfo": memoria.read_text(encoding="ascii").splitlines()[0] if memoria.exists() else None,
        "cuda_visible_devices": os.environ.get("CUDA_VISIBLE_DEVICES"),
        "gpu_nvidia": saida_comando("nvidia-smi", "--query-gpu=index,name,memory.total,driver_version",
                                    "--format=csv,noheader"),
        "python": platform.python_version(),
        "g++_no_path": saida_comando("g++", "--version"),
        "mpic++_no_path": saida_comando("mpic++", "--showme:version"),
        "launcher_mpi": launcher,
        "launcher_mpi_versao": saida_comando(launcher, "--version"),
        "nvc++_no_path": saida_comando("nvc++", "--version"),
        "compilacao_informada": args.compilacao,
        "nota_ambiente": args.nota_ambiente,
        "binarios": {nome: dict(caminho=str(caminho), sha256=hash_arquivo(caminho))
                     for nome, caminho in binarios.items()},
    }


def executar(comando, ambiente, timeout, confirmar_gpu=False):
    resultado = subprocess.run(comando, env=ambiente, capture_output=True, text=True,
                               encoding="utf-8", errors="replace", timeout=timeout)
    if resultado.returncode != 0:
        diagnostico = resultado.stderr.strip() or resultado.stdout.strip()
        raise RuntimeError(f"Falha de {Path(comando[0]).name} ({resultado.returncode}): {diagnostico}")
    if confirmar_gpu and CONFIRMACAO_GPU not in resultado.stdout.splitlines():
        raise RuntimeError("OpenACC não confirmou execução em GPU NVIDIA")
    tempos = TEMPO.findall(resultado.stdout)
    if len(tempos) != 1:
        raise RuntimeError("A execução deve retornar exatamente um tempo")
    tempo = float(tempos[0])
    if not math.isfinite(tempo) or tempo <= 0:
        raise RuntimeError(f"Tempo de execução inválido: {tempos[0]}")
    return tempo


def medir(args):
    bin_dir = args.bin_dir.resolve()
    sufixo = ".exe" if os.name == "nt" else ""
    nomes = ["sequencial", "mpi"] if args.openacc == "omitido" else ["sequencial", "mpi", "openacc"]
    binarios = {nome: bin_dir / f"log-{nome}{sufixo}" for nome in nomes}
    for caminho in binarios.values():
        if not caminho.is_file():
            raise FileNotFoundError(f"Executável não encontrado: {caminho}")
    launcher = shutil.which(args.launcher_mpi)
    if not launcher:
        raise FileNotFoundError(f"Lançador MPI não encontrado: {args.launcher_mpi}")
    reais = [descrever_entrada(f"real-{i:02d}", "real", p.resolve(strict=True))
             for i, p in enumerate(args.imagem_real, 1)]

    pasta = args.saida.resolve()
    pasta.mkdir(parents=True)
    (pasta / "entradas").mkdir()
    meta = {
        "estado": "em_execucao",
        "inicio_utc": datetime.now(timezone.utc).isoformat(),
        "repeticoes": args.repeticoes,
        "aquecimentos_por_configuracao": 1,
        "semente_ordem": 42,
        "tamanhos_sinteticos": args.tamanhos,
        "processos_mpi": args.processos,
        "modo_openacc": args.openacc,
        "indice_gpu": args.indice_gpu if args.openacc == "gpu" else None,
        "argumentos_mpi": args.mpi_arg,
        "linhas_csv": 0,
    }

    def salvar_metadados():
        parcial = pasta / "metadados.tmp"
        parcial.write_text(json.dumps(meta, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        parcial.replace(pasta / "metadados.json")

    try:
        meta["ambiente"] = inventario(args, launcher, binarios)
        sint = []
        for lado in args.tamanhos:
            nome = f"sintetica-{lado}"
            pgm = pasta / "entradas" / f"{nome}.pgm"
            gerar_sintetica(pgm, lado)
            sint.append(descrever_entrada(nome, "sintetica", pgm))
        entradas = sint + reais
        meta["entradas"] = entradas
        salvar_metadados()

        configs = [("sequencial", "cpu", "", "")]
        configs += [("mpi", "cpu", p, "") for p in args.processos]
        if args.openacc != "omitido":
            dispositivo = args.openacc
            indice = args.indice_gpu if dispositivo == "gpu" else ""
            configs.append(("openacc", dispositivo, "", indice))

        def rodar(entrada, config):
            nome, dispositivo, processos, indice = config
            comando = [str(binarios[nome]), entrada["caminho"]]
            ambiente = os.environ.copy()
            ambiente["LC_ALL"] = "C"
            ambiente.pop("LOG_OPENACC_EXIGIR_GPU", None)
            if nome == "mpi":
                comando = [launcher, *args.mpi_arg, "-n", str(processos), *comando]
            gpu = nome == "openacc" and dispositivo == "gpu"
            if gpu:
                ambiente.update(ACC_DEVICE_TYPE="nvidia", ACC_DEVICE_NUM=str(indice),
                                NVCOMPILER_ACC_DEVICE_TYPE="nvidia", NVCOMPILER_ACC_DEVICE_NUM=str(indice),
                                LOG_OPENACC_EXIGIR_GPU="1")
            elif nome == "openacc":
                ambiente.update(ACC_DEVICE_TYPE="host", NVCOMPILER_ACC_DEVICE_TYPE="host")
                ambiente.pop("ACC_DEVICE_NUM", None)
                ambiente.pop("NVCOMPILER_ACC_DEVICE_NUM", None)
            try:
                return executar(comando, ambiente, args.timeout, confirmar_gpu=gpu)
            except (RuntimeError, ValueError, OSError, subprocess.TimeoutExpired) as erro:
                raise RuntimeError(f"{entrada['entrada']}, {nome}/{dispositivo} (p={processos or '-'}): {erro}") from erro

        matriz = list(product(entradas, configs))
        if args.openacc == "gpu":
            # Confirma o offload logo no primeiro aquecimento.
            matriz.insert(0, matriz.pop(len(configs)-1))
        ordem = random.Random(meta["semente_ordem"])
        with (pasta / "medicoes.csv").open("w", encoding="utf-8", newline="") as arquivo:
            writer = csv.DictWriter(arquivo, fieldnames=COLUNAS, extrasaction="ignore")
            writer.writeheader()
            arquivo.flush()
            for entrada, config in matriz:
                rodar(entrada, config)
            for repeticao in range(1, args.repeticoes + 1):
                ordem.shuffle(matriz)
                for entrada, config in matriz:
                    nome, dispositivo, processos, indice = config
                    tempo = rodar(entrada, config)
                    writer.writerow(dict(entrada, implementacao=nome, dispositivo=dispositivo,
                                         processos_mpi=processos, indice_gpu=indice,
                                         repeticao=repeticao, tempo_s=tempo))
                    arquivo.flush()
                    meta["linhas_csv"] += 1
        meta["estado"] = "concluido"
    except (RuntimeError, ValueError, OSError, subprocess.TimeoutExpired, KeyboardInterrupt) as erro:
        meta["estado"] = "interrompido"
        meta["erro"] = str(erro) or "Interrupção pelo usuário"
        raise
    finally:
        meta["fim_utc"] = datetime.now(timezone.utc).isoformat()
        salvar_metadados()

    print(f"{meta['linhas_csv']} medições gravadas em {pasta / 'medicoes.csv'}")


if __name__ == "__main__":
    try:
        medir(argumentos())
    except (RuntimeError, ValueError, OSError, subprocess.TimeoutExpired, KeyboardInterrupt) as erro:
        sys.exit(str(erro) or "Coleta interrompida")
