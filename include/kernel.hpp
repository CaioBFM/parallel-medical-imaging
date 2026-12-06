#pragma once

#include <cmath>
#include <vector>

inline const std::vector<float> sigmasLoG = {1, 2, 3, 4, 5, 7, 9};

// A Gaussiana 2D é o produto dos pesos de dois filtros 1D normalizados.
inline std::vector<float> gerarKernelGaussiano1D(float sigma, int raio) {
    std::vector<float> pesos(2 * raio + 1);
    const float denominador = 2.0f * sigma * sigma;
    float soma = 0.0f;
    for (int i = -raio; i <= raio; ++i) {
        const float peso = std::exp(-(i * i) / denominador);
        pesos[i + raio] = peso;
        soma += peso;
    }
    for (float &peso : pesos) {
        peso /= soma;
    }
    return pesos;
}

#ifdef _OPENACC
#pragma acc routine seq
#endif
inline int limitarVizinho(int posicao, int deslocamento, int tamanho) {
    if (deslocamento < -posicao) {
        return 0;
    }
    if (deslocamento > tamanho - 1 - posicao) {
        return tamanho - 1;
    }
    return posicao + deslocamento;
}

#ifdef _OPENACC
#pragma acc routine seq
#endif
inline float suavizarPixelHorizontal(const float *linha, int x, int largura,
                                     const float *pesos, int raio) {
    float soma = 0.0f;
    for (int i = -raio; i <= raio; ++i) {
        soma += linha[limitarVizinho(x, i, largura)] * pesos[i + raio];
    }
    return soma;
}

#ifdef _OPENACC
#pragma acc routine seq
#endif
inline float suavizarPixelVertical(const float *horizontal, int x, int y,
                                   int largura, int altura, int primeiraLinha,
                                   const float *pesos, int raio) {
    float soma = 0.0f;
    for (int i = -raio; i <= raio; ++i) {
        const int vizinho = limitarVizinho(y, i, altura) - primeiraLinha;
        soma += horizontal[vizinho * largura + x] * pesos[i + raio];
    }
    return soma;
}

#ifdef _OPENACC
#pragma acc routine seq
#endif
inline float aplicarLaplacianoPixel(const float *suavizada, int x, int y,
                                   int largura, int altura, int primeiraLinha) {
    const int centro = (y - primeiraLinha) * largura;
    const int acima = (limitarVizinho(y, -1, altura) - primeiraLinha) * largura;
    const int abaixo = (limitarVizinho(y, 1, altura) - primeiraLinha) * largura;
    float soma = suavizada[acima + x];
    soma += suavizada[centro + limitarVizinho(x, -1, largura)];
    soma += -4.0f * suavizada[centro + x];
    soma += suavizada[centro + limitarVizinho(x, 1, largura)];
    soma += suavizada[abaixo + x];
    return soma;
}
