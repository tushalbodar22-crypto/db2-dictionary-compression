#pragma once

#include "compressed_column.hpp"
#include "core/global_definitions.hpp"
#include <iterator>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <cereal/types/vector.hpp>
#include <cereal/types/unordered_map.hpp>

namespace CoGaDB {

    template<class T>
    class DictionaryCompressedColumn : public CompressedColumn<DictionaryCompressedColumn, T> {
    public:
        using value_type = T;

        explicit DictionaryCompressedColumn(std::string name)
            : CompressedColumn<DictionaryCompressedColumn, T>(std::move(name)) {}

    private:
        std::unordered_map<T, uint32_t> value_to_code;
        std::vector<T> code_to_value;
        std::vector<uint32_t> column;

        uint32_t get_or_create_code(const T &value) {
            auto it = value_to_code.find(value);
            if (it != value_to_code.end())
                return it->second;

            uint32_t code = static_cast<uint32_t>(code_to_value.size());
            value_to_code[value] = code;
            code_to_value.push_back(value);
            return code;
        }

    public:
        // ---------------- INSERT ----------------
        void insert_impl(const ColumnType &new_value) {
            T value = std::get<T>(new_value);
            column.push_back(get_or_create_code(value));
        }

        void insert_impl(const value_type &new_value) {
            column.push_back(get_or_create_code(new_value));
        }

        template<std::input_iterator InputIterator, std::sentinel_for<InputIterator> Sentinel>
        void insert_impl(const InputIterator &first, const Sentinel &last) {
            for (auto it = first; it != last; ++it) {
                insert_impl(*it);
            }
        }

        // ---------------- UPDATE ----------------
        void update_impl(TID tid, const ColumnType &new_value) {
            T value = std::get<T>(new_value);
            column[tid] = get_or_create_code(value);
        }

        void update_impl(const PositionList &tids, const ColumnType &new_value) {
            T value = std::get<T>(new_value);
            uint32_t code = get_or_create_code(value);

            for (auto tid: tids) {
                column[tid] = code;
            }
        }

        // ---------------- REMOVE ----------------
        void remove_impl(TID tid) {
            column.erase(column.begin() + tid);
        }

        void remove_impl(const PositionList &tids) {
            for (auto it = tids.rbegin(); it != tids.rend(); ++it) {
                column.erase(column.begin() + *it);
            }
        }

        // ---------------- CLEAR ----------------
        void clearContent_impl() {
            column.clear();
            value_to_code.clear();
            code_to_value.clear();
        }

        // ---------------- GET -------------
        ColumnType get_impl(TID tid) {
            return code_to_value[column[tid]];
        }

        ColumnType get_impl(TID tid) const {
            return code_to_value[column[tid]];
        }

        // ---------------- PRINT ----------------
        std::string print_impl() const noexcept {
            std::string result;
            for (auto code: column) {
                result += std::to_string(code) + " ";
            }
            return result;
        }

        // ---------------- SIZE ----------------
        size_t size_impl() const noexcept {
            return column.size();
        }

        // ---------------- MEMORY ----------------
        size_t getSizeInBytes_impl() const noexcept {
            return column.size() * sizeof(uint32_t) + code_to_value.size() * sizeof(T) + value_to_code.size() * (sizeof(T) + sizeof(uint32_t));
        }

        // ---------------- COPY ---
        std::unique_ptr<DictionaryCompressedColumn> copy_impl() const {
            auto copy = std::make_unique<DictionaryCompressedColumn>(this->getName());
            copy->value_to_code = value_to_code;
            copy->code_to_value = code_to_value;
            copy->column = column;
            return copy;
        }

        // ---------------- SERIALIZATION ----------------
        template<class Archive>
        void serialize(Archive &archive) {
            archive(value_to_code, code_to_value, column);
        }
    };

}// namespace CoGaDB