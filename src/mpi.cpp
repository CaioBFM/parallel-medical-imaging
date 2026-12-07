#include <algorithm>
#include <exception>
#include <iostream>
#include <mpi.h>
#include <vector>
#include "../include/imagem.hpp"
#include "../include/log_faixa.hpp"
#include "../include/deteccao.hpp"

using namespace std;

vector<vector<float>> aplicarLoGMultiescala(const vector<float> &imagem,
                                            int largura, int altura,
                                            int rank, int nprocessos,
                                            const vector<float> &sigmas) {
    vector<int> quantidades(nprocessos);
    vector<int> deslocamentos(nprocessos);
    // Os primeiros ranks recebem uma linha extra quando a divisão tem resto.
    const int linhasBase = altura / nprocessos;
    const int resto = altura % nprocessos;
    for (int i = 0; i < nprocessos; ++i) {
        quantidades[i] = (linhasBase + (i < resto)) * largura;
        deslocamentos[i] = (i * linhasBase + min(i, resto)) * largura;
    }

    const int inicio = deslocamentos[rank] / largura;
    const int fim = inicio + quantidades[rank] / largura;
    vector<vector<float>> respostas;
    if (rank == 0) {
        respostas.reserve(sigmas.size());
    }

    for (float sigma : sigmas) {
        const auto local = calcularLoGFaixa(imagem, largura, altura, sigma, inicio, fim);
        float *resultado = nullptr;
        if (rank == 0) {
            respostas.emplace_back(largura * altura);
            resultado = respostas.back().data();
        }

        // Só o processo 0 precisa das respostas completas para detectar candidatos.
        MPI_Gatherv(local.data(), quantidades[rank], MPI_FLOAT,
                    resultado, quantidades.data(), deslocamentos.data(), MPI_FLOAT, 0, MPI_COMM_WORLD);
    }
    return respostas;
}

int main(int argc, char *argv[]) {
    // Inicializa MPI; o processo 0 prepara a imagem e reúne os resultados.
    MPI_Init(&argc, &argv);

    int rank;
    int nprocessos;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nprocessos);

    int dimensoes[2];
    int entradaValida = 1;
    vector<float> imagem;

    if (rank == 0) {
        if (argc > 2) {
            cerr << "Uso: " << argv[0] << " [imagem.pgm]" << endl;
            entradaValida = 0;
        } else {
            const char *caminho = argc == 2 ? argv[1] : nullptr;
            try {
                imagem = prepararImagemEntrada(caminho, dimensoes[0], dimensoes[1]);
            } catch (const exception &erro) {
                cerr << "Erro ao ler '" << (caminho ? caminho : "imagem sintética")
                     << "': " << erro.what() << endl;
                entradaValida = 0;
            }
        }
    }

    // Todos os processos precisam saber se podem continuar antes de receber a imagem.
    MPI_Bcast(&entradaValida, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (!entradaValida) {
        MPI_Finalize();
        return 1;
    }

    MPI_Bcast(dimensoes, 2, MPI_INT, 0, MPI_COMM_WORLD);
    const int largura = dimensoes[0];
    const int altura = dimensoes[1];
    const int totalPixels = largura * altura;
    if (rank != 0) {
        imagem.resize(totalPixels);
    }
    MPI_Bcast(imagem.data(), totalPixels, MPI_FLOAT, 0, MPI_COMM_WORLD);

    MPI_Barrier(MPI_COMM_WORLD);
    const double tempoInicio = MPI_Wtime();
    auto respostas = aplicarLoGMultiescala(imagem, largura, altura, rank, nprocessos, sigmasLoG);

    vector<Candidato> candidatos;
    if (rank == 0)
        candidatos = detectarCandidatos(respostas, sigmasLoG, largura, altura, limiarLoG);

    double tempoFim = MPI_Wtime();
    double tempoLocal = tempoFim - tempoInicio;
    double tempoGlobal = 0.0;
    MPI_Reduce(&tempoLocal, &tempoGlobal, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        for (const auto &candidato : candidatos) {
            cout << "Candidato encontrado em (" << candidato.x << ", " << candidato.y
                 << ") com sigma = " << candidato.sigma
                 << " e resposta = " << candidato.resposta << endl;
        }

        cout << "Tempo total de execução: " << tempoGlobal << " segundos" << endl;
    }

    MPI_Finalize();

    return 0;
}
