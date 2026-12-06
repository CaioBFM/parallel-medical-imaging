#pragma once

#include <algorithm>
#include <cctype>
#include <charconv>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

// Preenche uma imagem com um círculo de intensidade definida.
inline void desenharCirculo(vector<float> &imagem,
                            int largura,
                            int altura,
                            int centroX,
                            int centroY,
                            int raio,
                            float intensidade) {
    for (int j = 0; j < altura; ++j) {
        for (int i = 0; i < largura; ++i) {
            int dx = i - centroX;
            int dy = j - centroY;

            if (dx * dx + dy * dy <= raio * raio) {
                imagem[j * largura + i] = intensidade;
            }
        }
    }
}

inline string lerTokenPGM(istream &arquivo) {
    arquivo >> ws;
    while (arquivo.peek() == '#') {
        arquivo.ignore(numeric_limits<streamsize>::max(), '\n');
        arquivo >> ws;
    }

    string token;
    for (int caractere = arquivo.peek();
         caractere != char_traits<char>::eof() && caractere != '#' && !isspace(caractere);
         caractere = arquivo.peek()) {
        token.push_back(static_cast<char>(arquivo.get()));
    }
    return token;
}

inline int lerInteiroPGM(istream &arquivo, const char *mensagemErro) {
    const string token = lerTokenPGM(arquivo);
    const char *fim = token.data() + token.size();
    int valor = 0;
    const auto resultado = from_chars(token.data(), fim, valor);
    if (resultado.ec != errc{} || resultado.ptr != fim) {
        throw runtime_error(mensagemErro);
    }
    return valor;
}

// Lê PGM em texto (P2) e converte as intensidades para a faixa de 0 a 255.
inline vector<float> lerImagemPGM(const string &caminho, int &largura, int &altura) {
    ifstream arquivo(caminho);
    if (!arquivo) {
        throw runtime_error("não foi possível abrir o arquivo");
    }
    if (lerTokenPGM(arquivo) != "P2") {
        throw runtime_error("formato inválido, esperado PGM em texto (P2)");
    }

    const int colunas = lerInteiroPGM(arquivo, "largura inválida");
    const int linhas = lerInteiroPGM(arquivo, "altura inválida");
    const int maximo = lerInteiroPGM(arquivo, "intensidade máxima inválida");
    if (colunas <= 0 || linhas <= 0 || colunas > numeric_limits<int>::max() / linhas) {
        throw runtime_error("dimensões inválidas");
    }
    if (maximo < 1 || maximo > 65535) {
        throw runtime_error("intensidade máxima deve estar entre 1 e 65535");
    }

    vector<float> imagem;
    const int total = colunas * linhas;
    const float escala = 255.0f / maximo;
    for (int i = 0; i < total; ++i) {
        const int pixel = lerInteiroPGM(arquivo, "pixel inválido ou imagem incompleta");
        if (pixel < 0 || pixel > maximo) {
            throw runtime_error("pixel fora da faixa de intensidades");
        }
        imagem.push_back(pixel * escala);
    }
    if (!lerTokenPGM(arquivo).empty() || arquivo.bad()) {
        throw runtime_error("dados extras ou erro de leitura após a imagem");
    }

    largura = colunas;
    altura = linhas;
    return imagem;
}

inline vector<float> prepararImagemEntrada(const char *caminho, int &largura, int &altura) {
    if (caminho != nullptr) {
        return lerImagemPGM(caminho, largura, altura);
    }

    largura = 128;
    altura = 128;
    vector<float> imagem(largura * altura, 20.0f);
    desenharCirculo(imagem, largura, altura, 25, 25, 3, 220.0f);
    desenharCirculo(imagem, largura, altura, 90, 35, 6, 220.0f);
    desenharCirculo(imagem, largura, altura, 65, 95, 10, 220.0f);
    return imagem;
}

// Grava a imagem no formato PGM em texto (P2).
inline void salvarImagem(const vector<float> &imagem,
                         int largura,
                         int altura,
                         const string &caminho) {
    ofstream arquivo(caminho);

    arquivo << "P2\n";
    arquivo << largura << " " << altura << "\n";
    arquivo << "255\n";

    for (int y = 0; y < altura; y++) {
        for (int x = 0; x < largura; x++) {
            int pixel = static_cast<int>(imagem[y * largura + x]);
            arquivo << clamp(pixel, 0, 255) << " ";
        }

        arquivo << "\n";
    }

    arquivo.close();
}
