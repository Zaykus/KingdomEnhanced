#pragma once
#include <string>
#include <vector>

struct CatalogEntry {
    std::string key;
    std::string name;
    std::string nameZh;
    std::string nameKo;
    std::string nameAr;
    std::string description;
    std::string descriptionZh;
    std::string descriptionKo;
    std::string descriptionAr;
    std::string advice;
    std::string adviceZh;
    std::string adviceKo;
    std::string adviceAr;
    std::string category;
    std::string categoryZh;
    std::string categoryKo;
    std::string categoryAr;
};

void InitCatalog();
const std::vector<CatalogEntry>& GetCatalogEntries();
const CatalogEntry* FindCatalogEntry(const std::string& key);
const CatalogEntry* ResolveCatalogByName(const std::string& rawName);
