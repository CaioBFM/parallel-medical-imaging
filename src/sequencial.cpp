#include <chrono>
#include <iostream>
#include <vector>
#include "../include/imagem.hpp"
#include "../include/log_faixa.hpp"
#include "../include/deteccao.hpp"

using namespace std;

vector<vector<float>> aplicarLoGMultiescala(const vector<float> &imagem,
                                            int largura, int altura,
                                            const vector<float> &sigmas) {
    vector<vector<float>> respostas;
    respostas.reserve(sigmas.size());
    for (float sigma : sigmas) {
        respostas.push_back(calcularLoGFaixa(imagem, largura, altura, sigma, 0, altura));
    }
    return respostas;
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

    if (caminho == nullptr) {
        salvarImagem(imagem, largura, altura, "data/sintetica.pgm");
    }

    return 0;
}
