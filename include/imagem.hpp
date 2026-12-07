#pragma once

#include <cctype>
#include <charconv>
#include <fstream>
#include <istream>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

// Preenche uma imagem com um círculo de intensidade definida.
inline void desenharCirculo(std::vector<float> &imagem,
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

inline std::string lerTokenPGM(std::istream &arquivo) {
    arquivo >> std::ws;
    while (arquivo.peek() == '#') {
        arquivo.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        arquivo >> std::ws;
    }

    std::string token;
    for (int caractere = arquivo.peek();
         caractere != std::char_traits<char>::eof() && caractere != '#' && !std::isspace(caractere);
         caractere = arquivo.peek()) {
        token.push_back(static_cast<char>(arquivo.get()));
    }
    return token;
}

inline int lerInteiroPGM(std::istream &arquivo, const char *mensagemErro) {
    const std::string token = lerTokenPGM(arquivo);
    const char *fim = token.data() + token.size();
    int valor = 0;
    const auto resultado = std::from_chars(token.data(), fim, valor);
    if (resultado.ec != std::errc{} || resultado.ptr != fim) {
        throw std::runtime_error(mensagemErro);
    }
    return valor;
}

// Lê PGM em texto (P2) e converte as intensidades para a faixa de 0 a 255.
inline std::vector<float> lerImagemPGM(const std::string &caminho, int &largura, int &altura) {
    std::ifstream arquivo(caminho);
    if (!arquivo) {
        throw std::runtime_error("não foi possível abrir o arquivo");
    }
    if (lerTokenPGM(arquivo) != "P2") {
        throw std::runtime_error("formato inválido, esperado PGM em texto (P2)");
    }

    const int colunas = lerInteiroPGM(arquivo, "largura inválida");
    const int linhas = lerInteiroPGM(arquivo, "altura inválida");
    const int maximo = lerInteiroPGM(arquivo, "intensidade máxima inválida");
    if (colunas <= 0 || linhas <= 0 || colunas > std::numeric_limits<int>::max() / linhas) {
        throw std::runtime_error("dimensões inválidas");
    }
    if (maximo < 1 || maximo > 65535) {
        throw std::runtime_error("intensidade máxima deve estar entre 1 e 65535");
    }

    std::vector<float> imagem;
    const int total = colunas * linhas;
    const float escala = 255.0f / maximo;
    for (int i = 0; i < total; ++i) {
        const int pixel = lerInteiroPGM(arquivo, "pixel inválido ou imagem incompleta");
        if (pixel < 0 || pixel > maximo) {
            throw std::runtime_error("pixel fora da faixa de intensidades");
        }
        imagem.push_back(pixel * escala);
    }
    if (!lerTokenPGM(arquivo).empty() || arquivo.bad()) {
        throw std::runtime_error("dados extras ou erro de leitura após a imagem");
    }

    largura = colunas;
    altura = linhas;
    return imagem;
}

inline std::vector<float> prepararImagemEntrada(const char *caminho, int &largura, int &altura) {
    if (caminho != nullptr) {
        return lerImagemPGM(caminho, largura, altura);
    }

    largura = 128;
    altura = 128;
    std::vector<float> imagem(largura * altura, 20.0f);
    desenharCirculo(imagem, largura, altura, 25, 25, 3, 220.0f);
    desenharCirculo(imagem, largura, altura, 90, 35, 6, 220.0f);
    desenharCirculo(imagem, largura, altura, 65, 95, 10, 220.0f);
    return imagem;
}
