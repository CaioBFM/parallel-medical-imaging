#include <chrono>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <openacc.h>
#include <vector>
#include "../include/imagem.hpp"
#include "../include/kernel.hpp"
#include "../include/deteccao.hpp"

using namespace std;

vector<vector<float>> aplicarLoGMultiescala(const vector<float> &imagem,
                                            int largura, int altura,
                                            const vector<float> &sigmas) {
    const int total = largura * altura;
    vector<float> temporario(total);
    vector<float> suavizacao(total);
    const float *entrada = imagem.data();
    float *horizontal = temporario.data();
    float *suavizada = suavizacao.data();

    vector<vector<float>> respostas;
    respostas.reserve(sigmas.size());
    // A entrada e os intermediários permanecem no dispositivo entre as escalas.
    #pragma acc data copyin(entrada[0:total]) create(horizontal[0:total], suavizada[0:total])
    {
        for (float sigma : sigmas) {
            const int raio = static_cast<int>(std::ceil(3 * sigma));
            const auto kernel = gerarKernelGaussiano1D(sigma, raio);
            const float *pesos = kernel.data();
            const int tamanho = static_cast<int>(kernel.size());
            const float normalizacao = -sigma * sigma;

            respostas.emplace_back(total);
            float *resposta = respostas.back().data();
            // Os dois passes consultam os mesmos pesos no dispositivo.
            #pragma acc data copyin(pesos[0:tamanho])
            {
                #pragma acc parallel loop collapse(2) present(entrada[0:total], horizontal[0:total], pesos[0:tamanho])
                for (int y = 0; y < altura; ++y) {
                    for (int x = 0; x < largura; ++x) {
                        horizontal[y * largura + x] =
                            suavizarPixelHorizontal(entrada + y * largura, x, largura, pesos, raio);
                    }
                }

                #pragma acc parallel loop collapse(2) present(horizontal[0:total], suavizada[0:total], pesos[0:tamanho])
                for (int y = 0; y < altura; ++y) {
                    for (int x = 0; x < largura; ++x) {
                        suavizada[y * largura + x] =
                            suavizarPixelVertical(horizontal, x, y, largura, altura, 0, pesos, raio);
                    }
                }
            }

            // Só o mapa LoG volta à CPU para a detecção.
            #pragma acc parallel loop collapse(2) present(suavizada[0:total]) copyout(resposta[0:total])
            for (int y = 0; y < altura; ++y) {
                for (int x = 0; x < largura; ++x) {
                    resposta[y * largura + x] = normalizacao *
                        aplicarLaplacianoPixel(suavizada, x, y, largura, altura, 0);
                }
            }
        }
    }
    return respostas;
}

bool confirmarGpuNvidia() {
    if (acc_get_num_devices(acc_device_nvidia) == 0) {
        return false;
    }

    int executouNaGpu = 0;
    #pragma acc serial copyout(executouNaGpu)
    {
        executouNaGpu = acc_on_device(acc_device_nvidia);
    }
    return executouNaGpu != 0;
}

int main(int argc, char *argv[]) {
    if (argc > 2) {
        cerr << "Uso: " << argv[0] << " [imagem.pgm]" << endl;
        return 1;
    }

    int largura;
    int altura;
    vector<float> imagem;
    const char *caminho = argc == 2 ? argv[1] : nullptr;

    try {
        imagem = prepararImagemEntrada(caminho, largura, altura);
    } catch (const exception &erro) {
        cerr << "Erro ao ler '" << (caminho ? caminho : "imagem sintética")
             << "': " << erro.what() << endl;
        return 1;
    }

    if (getenv("LOG_OPENACC_EXIGIR_GPU") != nullptr) {
        if (!confirmarGpuNvidia()) {
            cerr << "OpenACC não executou em GPU NVIDIA." << endl;
            return 1;
        }
        cout << "Dispositivo OpenACC: GPU NVIDIA confirmada" << endl;
    }

    auto tempoInicio = chrono::steady_clock::now();

    vector<vector<float>> respostas = aplicarLoGMultiescala(imagem, largura, altura, sigmasLoG);

    vector<Candidato> candidatos = detectarCandidatos(respostas, sigmasLoG, largura, altura, limiarLoG);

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

    return 0;
}
