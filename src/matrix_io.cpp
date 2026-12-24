#include "matrix_io.hpp"

#include <cctype>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace routeopt {
namespace {

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::vector<std::string> split_csv_line(const std::string& line) {
    std::vector<std::string> cells;
    std::string current;
    for (char ch : line) {
        if (ch == ',') {
            cells.push_back(trim(current));
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    cells.push_back(trim(current));
    return cells;
}

}  // namespace

DistanceMatrix load_matrix_csv(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("failed to open matrix file: " + path);
    }

    std::vector<std::vector<double>> rows;
    std::string line;
    std::size_t line_no = 0;
    while (std::getline(in, line)) {
        ++line_no;
        const std::string stripped = trim(line);
        if (stripped.empty()) {
            continue;
        }
        const auto cells = split_csv_line(stripped);
        std::vector<double> row;
        row.reserve(cells.size());
        for (const auto& cell : cells) {
            if (cell.empty()) {
                throw std::runtime_error("empty CSV cell at line " + std::to_string(line_no));
            }
            try {
                std::size_t idx = 0;
                const double value = std::stod(cell, &idx);
                if (idx != cell.size()) {
                    throw std::runtime_error("trailing characters");
                }
                row.push_back(value);
            } catch (const std::exception&) {
                throw std::runtime_error("invalid numeric value '" + cell +
                                         "' at line " + std::to_string(line_no));
            }
        }
        rows.push_back(std::move(row));
    }

    if (rows.empty()) {
        throw std::runtime_error("matrix file is empty: " + path);
    }
    const std::size_t n = rows.size();
    for (std::size_t i = 0; i < n; ++i) {
        if (rows[i].size() != n) {
            throw std::runtime_error("matrix is not square: row " + std::to_string(i) +
                                     " has " + std::to_string(rows[i].size()) +
                                     " columns, expected " + std::to_string(n));
        }
    }

    DistanceMatrix dist(n);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            dist(i, j) = rows[i][j];
        }
    }
    return dist;
}

std::string matrix_to_csv_string(const DistanceMatrix& dist) {
    std::ostringstream oss;
    oss << std::setprecision(std::numeric_limits<double>::max_digits10);
    const std::size_t n = dist.size();
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            if (j > 0) {
                oss << ',';
            }
            oss << dist(i, j);
        }
        oss << '\n';
    }
    return oss.str();
}

void save_matrix_csv(const DistanceMatrix& dist, const std::string& path) {
    std::ofstream out(path);
    if (!out) {
        throw std::runtime_error("failed to write matrix file: " + path);
    }
    out << matrix_to_csv_string(dist);
    if (!out) {
        throw std::runtime_error("failed while writing matrix file: " + path);
    }
}

}  // namespace routeopt
