#include <iostream>
#include <mpi.h>
#include <vector>
#include <algorithm>
#include <cmath>
#include "../include/imagem.hpp"
#include "../include/kernel.hpp"
#include "../include/deteccao.hpp"

using namespace std;

vector<float> convolucaoMPI(
    const vector<float> &imagem,
    int largura,
    int altura,
    int rank,
    int nprocessos,
    const vector<float> &kernel,
    int tamanhoKernel) {
    // Divide as linhas entre processos e calcula apenas a faixa local.
    int linhasBase = altura / nprocessos;
    int resto = altura % nprocessos;

    int linhasLocais = linhasBase;

    if (rank < resto) {
        linhasLocais++;
    }

    int linhaInicial = rank * linhasBase + min(rank, resto);
    int linhaFinal = linhaInicial + linhasLocais;

    vector<float> resultado(largura * altura, 0.0f);
    int raio = tamanhoKernel / 2;
    
    for (int y = linhaInicial; y < linhaFinal; ++y) {
        for (int x = 0; x < largura; ++x) {
            float soma = 0.0f;

            for (int ky = -raio; ky <= raio; ++ky) {
                for (int kx = -raio; kx <= raio; ++kx) {
                    int vizinhoX = clamp(x + kx, 0, largura - 1);
                    int vizinhoY = clamp(y + ky, 0, altura - 1);
                    float peso = kernel[(ky + raio) * tamanhoKernel + (kx + raio)];
                    soma += imagem[vizinhoY * largura + vizinhoX] * peso;
                }
            }

            resultado[y * largura + x] = soma;
        }
    }

    vector<int> counts(nprocessos);
    vector<int> displs(nprocessos);

    for (int i = 0; i < nprocessos; ++i) {
        counts[i] = linhasBase * largura;
        if (i < resto) {
            counts[i] += largura;
        }
        displs[i] = (i * linhasBase + min(i, resto)) * largura;
    }

    vector<float> resultadoGlobal(largura * altura, 0.0f);

    MPI_Gatherv(&resultado[linhaInicial * largura], linhasLocais * largura, MPI_FLOAT,
                resultadoGlobal.data(), counts.data(), displs.data(), MPI_FLOAT, 0, MPI_COMM_WORLD);

    MPI_Bcast(resultadoGlobal.data(), resultadoGlobal.size(), MPI_FLOAT, 0, MPI_COMM_WORLD);

    return resultadoGlobal;
}

// Calcula uma resposta LoG para cada sigma: suaviza com Gaussiana, aplica
// o Laplaciano e normaliza por escala multiplicando por -sigma².
vector<vector<float>> aplicarLoGMultiescala(
    const vector<float> &imagem,
    int largura,
    int altura,
    int rank,
    int nprocessos,
    const vector<float> &sigmas) {
    // Executa as duas convoluções para cada sigma, com comunicação MPI.
    vector<vector<float>> respostas;
    vector<float> kernelLaplaciano = gerarKernelLaplaciano();

    for (float sigma : sigmas) {
        int tamanhoKernelGaussiano = 2 * ceil(3 * sigma) + 1;
        vector<float> kernelGaussiano = gerarKernelGaussiano(sigma, tamanhoKernelGaussiano);
        vector<float> imagemSuavizada = convolucaoMPI(imagem, largura, altura, rank, nprocessos, kernelGaussiano, tamanhoKernelGaussiano);
        vector<float> respostaLoG = convolucaoMPI(imagemSuavizada, largura, altura, rank, nprocessos, kernelLaplaciano, 3);

        for (float &valor : respostaLoG) {
            valor = valor * (-sigma * sigma);
        }

        respostas.push_back(std::move(respostaLoG));
    }

    return respostas;
}

int main(int argc, char *argv[]) {
    // Inicializa MPI; o processo 0 cria a imagem e reúne os resultados.
    MPI_Init(&argc, &argv);

    int rank;
    int nprocessos;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nprocessos);

    const int largura = 128;
    const int altura = 128;

    vector<float> imagem(largura * altura);

    if (rank == 0) {
        fill(imagem.begin(), imagem.end(), 20.0f);

        desenharCirculo(imagem, largura, altura, 25, 25, 3, 220.0f);
        desenharCirculo(imagem, largura, altura, 90, 35, 6, 220.0f);
        desenharCirculo(imagem, largura, altura, 65, 95, 10, 220.0f);
    }

    MPI_Bcast(imagem.data(), imagem.size(), MPI_FLOAT, 0, MPI_COMM_WORLD);

    vector<float> sigmas = {1, 2, 3, 4, 5, 7, 9};

    double tempoInicio = MPI_Wtime();
    MPI_Barrier(MPI_COMM_WORLD);
    auto respostas = aplicarLoGMultiescala(imagem, largura, altura, rank, nprocessos, sigmas);

    vector<Candidato> candidatos;
    if (rank == 0)
        candidatos = detectarCandidatos(respostas, sigmas, largura, altura, 80.0f);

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
