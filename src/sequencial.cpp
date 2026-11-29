#include <iostream>
#include <vector>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <utility>
#include <chrono>
#include "../include/imagem.hpp"
#include "../include/kernel.hpp"
#include "../include/deteccao.hpp"

using namespace std;

// Aplica o produto de cada janela da imagem pelos pesos do kernel e soma
// os produtos. Nas bordas, clamp replica o pixel mais próximo.
vector<float> convolucao(
    const vector<float> &imagem,
    int largura,
    int altura,
    const vector<float> &kernel,
    int tamanhoKernel) {
    // Calcula cada pixel usando a janela do kernel; nas bordas, repete o limite.
    vector<float> resultado(largura * altura, 0.0f);
    int raio = tamanhoKernel / 2;

    for (int y = 0; y < altura; ++y) {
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

    return resultado;
}

// Calcula uma resposta LoG para cada sigma: suaviza com Gaussiana, aplica
// o Laplaciano e normaliza por escala multiplicando por -sigma².
vector<vector<float>> aplicarLoGMultiescala(
    const vector<float> &imagem,
    int largura,
    int altura,
    const vector<float> &sigmas) {
    // Para cada escala, suaviza a imagem e calcula a resposta LoG normalizada.
    vector<vector<float>> respostas;
    vector<float> kernelLaplaciano = gerarKernelLaplaciano();

    for (float sigma : sigmas) {
        int tamanhoKernelGaussiano = 2 * ceil(3 * sigma) + 1;
        vector<float> kernelGaussiano = gerarKernelGaussiano(sigma, tamanhoKernelGaussiano);
        vector<float> imagemSuavizada = convolucao(imagem, largura, altura, kernelGaussiano, tamanhoKernelGaussiano);
        vector<float> respostaLoG = convolucao(imagemSuavizada, largura, altura, kernelLaplaciano, 3);

        for (float &valor : respostaLoG) {
            valor = valor * (-sigma * sigma);
        }

        respostas.push_back(std::move(respostaLoG));
    }

    return respostas;
}

// Monta a imagem sintética, executa o detector LoG e exibe os candidatos.
int main() {
    const int largura = 128;
    const int altura = 128;

    vector<float> imagem(largura * altura, 20.0f);

    desenharCirculo(imagem, largura, altura, 25, 25, 3, 220.0f);
    desenharCirculo(imagem, largura, altura, 90, 35, 6, 220.0f);
    desenharCirculo(imagem, largura, altura, 65, 95, 10, 220.0f);

    vector<float> sigmas = {1, 2, 3, 4, 5, 7, 9};

    auto tempoInicio = chrono::steady_clock::now();

    vector<vector<float>> respostas = aplicarLoGMultiescala(imagem, largura, altura, sigmas);

    vector<Candidato> candidatos = detectarCandidatos(respostas, sigmas, largura, altura, 80.0f);

    auto tempoFim = chrono::steady_clock::now();
    double duracao = chrono::duration<double>(tempoFim - tempoInicio).count();

    cout << "Candidatos encontrados: " << candidatos.size() << endl;
    cout << "Tempo de execução: " << duracao << " s" << endl;

    for (const auto& candidato : candidatos) {
        cout << "X: " << candidato.x
             << " | Y: " << candidato.y
             << " | Sigma: " << candidato.sigma
             << " | Resposta: " << candidato.resposta
             << endl;
    }

    salvarImagem(imagem, largura, altura, "data/sintetica.pgm");

    return 0;
}
