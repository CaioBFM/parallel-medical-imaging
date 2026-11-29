#include <vector>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <chrono>
#include "../include/imagem.hpp"
#include "../include/kernel.hpp"
#include "../include/deteccao.hpp"

using namespace std;

vector<float> convolucaoOpenACC(
    const vector<float> &imagem,
    int largura,
    int altura,
    const vector<float> &kernel,
    int tamanhoKernel) {
    // O laço de pixels é paralelizado pela diretiva OpenACC abaixo.
    vector<float> resultado(largura * altura, 0.0f);
    int raio = tamanhoKernel / 2;
	
    const float* imagemPtr = imagem.data();
    const float* kernelPtr = kernel.data();
    float* resultadoPtr = resultado.data();

    #pragma acc parallel loop collapse(2) copyin(imagemPtr[0:largura*altura], kernelPtr[0:tamanhoKernel*tamanhoKernel]) copyout(resultadoPtr[0:largura*altura])
    for (int y = 0; y < altura; ++y) {
        for (int x = 0; x < largura; ++x) {
            float soma = 0.0f;

            for (int ky = -raio; ky <= raio; ++ky) {
                for (int kx = -raio; kx <= raio; ++kx) {
                    int vizinhoX = clamp(x + kx, 0, largura - 1);
                    int vizinhoY = clamp(y + ky, 0, altura - 1);
                    float peso = kernelPtr[(ky + raio) * tamanhoKernel + (kx + raio)];
                    soma += imagemPtr[vizinhoY * largura + vizinhoX] * peso;
                }
            }

            resultadoPtr[y * largura + x] = soma;
        }
    }

    return resultado;
}

vector<vector<float>> aplicarLoGMultiescala(
    const vector<float> &imagem,
    int largura,
    int altura,
    const vector<float> &sigmas) {
    // Calcula a resposta LoG em cada escala da lista.
    vector<vector<float>> respostas;
    vector<float> kernelLaplaciano = gerarKernelLaplaciano();

    for (float sigma : sigmas) {
        int tamanhoKernelGaussiano = 2 * ceil(3 * sigma) + 1;
        vector<float> kernelGaussiano = gerarKernelGaussiano(sigma, tamanhoKernelGaussiano);
        vector<float> imagemSuavizada = convolucaoOpenACC(imagem, largura, altura, kernelGaussiano, tamanhoKernelGaussiano);
        vector<float> respostaLoG = convolucaoOpenACC(imagemSuavizada, largura, altura, kernelLaplaciano, 3);

        for (float &valor : respostaLoG) {
            valor = valor * (-sigma * sigma);
        }

        respostas.push_back(std::move(respostaLoG));
    }

    return respostas;
}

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

