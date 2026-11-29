// plot_timing.C — стоимость расчёта по конфигурациям адронной модели.
//
// Данные — output/timing/chunk_times.csv (собирается scripts/collect_times.sh из
// condor_history / sacct). Для каждого базового сценария рисуется холст из двух
// панелей по 8 пресетам:
//   (левая)  среднее wall-время на один 50000-событийный чанк  [мин];
//   (правая) ресурсно-нормированная стоимость: затраченные core-hours на 10^6
//            первичных событий  [ядро·ч]  =  Σ(wall × cpus) / events.
//
// Правая метрика не зависит от числа потоков и (в первом приближении) от
// планировщика, поэтому именно она пригодна для сравнения конфигураций и машин;
// левая показывает «стену» как её видит пользователь. Абсолютные значения
// привязаны к железу (модель CPU, частота, память) — сравнение пресетов внутри
// одной машины корректно, а переносить абсолютные числа между WSL2 и кластером
// нельзя без калибровки (см. RUNNING.md §5).
//
// Запуск:  root -l -q 'plot_timing.C+'
//          root -l -q 'plot_timing.C+("path/chunk_times.csv")'

#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cctype>

#include "TCanvas.h"
#include "TH1D.h"
#include "TPad.h"
#include "TLatex.h"
#include "TStyle.h"
#include "TSystem.h"

namespace {
struct Agg { double sumWall = 0.0; double sumCpuSec = 0.0; double sumEv = 0.0; long n = 0; };

const char* kPresets[8] = {"QGSP_BIC_HP", "QGSP_BIC", "QGSP_BERT_HP", "FTF_BIC",
                           "Shielding", "FTFP_BERT_HP", "QBBC", "INCLXX_HP"};
const double kEventsPerChunk = 50000.0;

void Mkdirs(const std::string& p) {
    std::string cur, part;
    std::stringstream ss(p);
    while (std::getline(ss, part, '/')) {
        cur += (cur.empty() ? "" : "/") + part;
        if (!cur.empty()) gSystem->mkdir(cur.c_str(), true);
    }
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::pair<std::string, std::string>> PresetItems() {
    std::vector<std::pair<std::string, std::string>> v;
    for (const char* k : kPresets) v.emplace_back(Lower(k), k);
    return v;
}

// One bar panel drawn into the current pad.
void DrawPanel(const std::string& yTitle, const char* xtitle,
               const std::vector<std::pair<std::string, std::string>>& items,
               const std::vector<double>& vals, int ndec) {
    const int n = (int)items.size();
    auto* h = new TH1D("hPanel", "", n, 0, n);
    h->SetStats(0);
    h->SetBarWidth(0.7);
    h->SetBarOffset(0.15);
    h->SetFillColor(kAzure - 4);
    h->SetLineColor(kBlack);
    h->GetXaxis()->SetTitle(xtitle);
    h->GetXaxis()->SetLabelSize(0.042);
    h->GetXaxis()->LabelsOption("v");
    h->GetYaxis()->SetTitle(yTitle.c_str());
    h->GetYaxis()->SetTitleSize(0.050);
    h->GetYaxis()->SetTitleOffset(1.15);
    h->GetYaxis()->SetLabelSize(0.042);

    double ymax = 0.0;
    for (int i = 0; i < n; ++i) { h->SetBinContent(i + 1, vals[i]); ymax = std::max(ymax, vals[i]); }
    h->GetYaxis()->SetRangeUser(0.0, (ymax > 0 ? ymax * 1.20 : 1.0));
    for (int i = 0; i < n; ++i) h->GetXaxis()->SetBinLabel(i + 1, items[i].second.c_str());
    h->Draw("B");

    TLatex t; t.SetTextFont(42); t.SetTextSize(0.036); t.SetTextAlign(21);
    for (int i = 0; i < n; ++i) {
        const double v = h->GetBinContent(i + 1);
        if (v <= 0) continue;
        t.DrawLatex(i + 0.5, v + ymax * 0.025, Form("%.*f", ndec, v));
    }
}

void Title(const std::string& main, const std::string& sub) {
    TLatex h; h.SetNDC(); h.SetTextFont(62); h.SetTextSize(0.045); h.SetTextAlign(12);
    h.DrawLatex(0.03, 0.955, Form("#bf{%s}", main.c_str()));
    TLatex s; s.SetNDC(); s.SetTextFont(42); s.SetTextSize(0.030); s.SetTextAlign(12);
    s.DrawLatex(0.03, 0.915, sub.c_str());
}

// Two-pad canvas for one scenario/group.
void DrawTwoPad(const std::string& main, const std::string& sub, const std::string& outpdf,
                const std::vector<std::pair<std::string, std::string>>& items,
                const std::vector<double>& wallMin, const std::vector<double>& coreH) {
    auto* c = new TCanvas("cTiming", main.c_str(), 2000, 900);
    auto* pl = new TPad("pl", "", 0.00, 0.00, 0.50, 0.87);
    auto* pr = new TPad("pr", "", 0.50, 0.00, 1.00, 0.87);
    pl->SetLeftMargin(0.11); pl->SetRightMargin(0.03); pl->SetBottomMargin(0.30);
    pr->SetLeftMargin(0.11); pr->SetRightMargin(0.03); pr->SetBottomMargin(0.30);
    pl->Draw(); pr->Draw();

    pl->cd(); DrawPanel("mean wall time per 50k-event chunk  [min]", "hadronic preset", items, wallMin, 1);
    pr->cd(); DrawPanel("allocated cost per 10^{6} primaries  [core-h]", "hadronic preset", items, coreH, 1);
    c->cd(); Title(main, sub);
    c->Print(outpdf.c_str());
    printf("  [Saved] %s\n", outpdf.c_str());
    delete c;
}

// Build the two value vectors for one aggregation map.
void FillValues(const std::map<std::string, Agg>& agg,
                const std::vector<std::pair<std::string, std::string>>& items,
                std::vector<double>& wallMin, std::vector<double>& coreH) {
    wallMin.assign(items.size(), 0.0);
    coreH.assign(items.size(), 0.0);
    for (size_t i = 0; i < items.size(); ++i) {
        auto it = agg.find(items[i].first);
        if (it == agg.end() || it->second.n == 0) continue;
        wallMin[i] = it->second.sumWall / it->second.n / 60.0;
        coreH[i]   = (it->second.sumCpuSec / 3600.0) / (it->second.sumEv / 1e6);
    }
}
}  // namespace

void plot_timing(const char* csv = "output/timing/chunk_times.csv") {
    gStyle->SetOptStat(0);
    std::ifstream in(csv);
    if (!in) { printf("[plot_timing] CSV not found: %s\n", csv); return; }

    std::string line;
    std::getline(in, line);  // header
    std::map<std::string, std::map<std::string, Agg>> byBase;   // base -> preset -> agg
    std::map<std::string, std::map<std::string, Agg>> byGroup;  // "sched|filt" -> preset -> agg

    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string f[6];
        for (int i = 0; i < 6 && std::getline(ss, f[i], ','); ++i) {}
        if (f[5].empty()) continue;
        const double wall = atof(f[5].c_str());
        const double cpus = f[4].empty() ? 1.0 : atof(f[4].c_str());
        const std::string kind = (f[2].find("nofilt") != std::string::npos) ? "nofilt" : "filt";
        for (auto* m : {&byBase[f[2]][f[3]], &byGroup[f[0] + "|" + kind][f[3]]}) {
            m->sumWall += wall; m->sumCpuSec += wall * cpus; m->sumEv += kEventsPerChunk; m->n++;
        }
    }

    const std::string outDir = "output/plots/analysis";
    Mkdirs(outDir);
    const auto items = PresetItems();

    for (const auto& kv : byBase) {
        std::vector<double> w, ch; FillValues(kv.second, items, w, ch);
        long nchunks = 0; for (const auto& p : kv.second) nchunks += p.second.n;
        DrawTwoPad("Computation cost per configuration: " + kv.first,
                   Form("%ld chunks x 50000 events; left = wall, right = allocated core-hours (wall x cpus)",
                        nchunks),
                   outDir + "/Timing_" + kv.first + ".pdf", items, w, ch);
    }
    for (const auto& kv : byGroup) {
        const std::string sched = kv.first.substr(0, kv.first.find('|'));
        const std::string kind = kv.first.substr(kv.first.find('|') + 1);
        const std::string main = std::string(sched == "htcondor" ? "monolayer" : "suspension") +
            (kind == "filt" ? ", with Al filter" : ", without filter");
        std::vector<double> w, ch; FillValues(kv.second, items, w, ch);
        DrawTwoPad("Computation cost: " + main +
                       (sched == "htcondor" ? " (HTCondor)" : " (SLURM)"),
                   "mean per 50k-event chunk (wall) and allocated core-hours per 10^6 primaries",
                   outDir + "/Timing_Overview_" + sched + "_" + kind + ".pdf", items, w, ch);
    }

    printf("[plot_timing] bases=%zu groups=%zu\n", byBase.size(), byGroup.size());
}
