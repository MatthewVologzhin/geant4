// plot_timing.C — длительность расчёта по конфигурациям адронной модели.
//
// Читает output/timing/chunk_times.csv (собирается scripts/collect_times.sh из
// condor_history / sacct) и для каждого базового сценария рисует столбики
// «среднее время на один 50000-событийный чанк» по 8 пресетам, плюс сводные
// холсты по планировщикам. Оформление как в plot.C: PDF, значения на столбиках,
// DistinctColor, легенды вне фрейма.
//
// Запуск:  root -l -q 'plot_timing.C+'
//          root -l -q 'plot_timing.C+("path/to/chunk_times.csv")'
//
// Время — wall-clock на чанк (зависит от числа потоков); внутри одного базового
// сценария все пресеты считались с одинаковым числом потоков, поэтому сравнение
// пресетов внутри базы корректно.

#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cctype>
#include <sys/stat.h>

#include "TCanvas.h"
#include "TH1D.h"
#include "TLatex.h"
#include "TStyle.h"
#include "TSystem.h"

namespace {
struct Agg { double sum = 0.0; long n = 0; };

const char* kPresets[8] = {"QGSP_BIC_HP", "QGSP_BIC", "QGSP_BERT_HP", "FTF_BIC",
                           "Shielding", "FTFP_BERT_HP", "QBBC", "INCLXX_HP"};

void Mkdirs(const std::string& p) {
    std::string cur;
    std::stringstream ss(p);
    std::string part;
    while (std::getline(ss, part, '/')) {
        cur += (cur.empty() ? "" : "/") + part;
        if (!cur.empty()) gSystem->mkdir(cur.c_str(), true);
    }
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// (CSV key = lowercase preset suffix, display label = canonical preset name)
std::vector<std::pair<std::string, std::string>> PresetItems() {
    std::vector<std::pair<std::string, std::string>> v;
    for (const char* k : kPresets) v.emplace_back(Lower(k), k);
    return v;
}

// Bar chart: mean chunk wall time [min] per preset. Returns nothing; saves a PDF.
void DrawBars(const std::string& title, const std::string& outpdf,
              const std::vector<std::pair<std::string, std::string>>& items,
              const std::map<std::string, Agg>& agg) {
    const int n = (int)items.size();
    if (n == 0) return;
    auto* h = new TH1D("hTiming", "", n, 0, n);
    h->SetStats(0);
    h->GetYaxis()->SetTitle("mean wall time per 50k-event chunk  [min]");
    h->GetXaxis()->SetTitle("hadronic preset");
    h->GetXaxis()->SetLabelSize(0.045);
    h->GetXaxis()->LabelsOption("v");
    h->SetBarWidth(0.7);
    h->SetBarOffset(0.15);
    h->SetFillColor(kAzure - 4);
    h->SetLineColor(kBlack);

    double ymax = 0.0;
    for (int i = 0; i < n; ++i) {
        auto it = agg.find(items[i].first);
        double v = (it != agg.end() && it->second.n > 0) ? it->second.sum / it->second.n / 60.0 : 0.0;
        h->SetBinContent(i + 1, v);
        h->GetXaxis()->SetBinLabel(i + 1, items[i].second.c_str());
        ymax = std::max(ymax, v);
    }
    h->GetYaxis()->SetRangeUser(0.0, (ymax > 0 ? ymax * 1.18 : 1.0));

    auto* c = new TCanvas("cTiming", title.c_str(), 1600, 1000);
    c->SetLeftMargin(0.12);
    c->SetBottomMargin(0.28);
    c->SetTopMargin(0.10);
    h->Draw("B");
    // value labels
    TLatex t; t.SetTextFont(42); t.SetTextSize(0.035); t.SetTextAlign(21);
    for (int i = 0; i < n; ++i) {
        double v = h->GetBinContent(i + 1);
        if (v <= 0) continue;
        t.DrawLatex(i + 0.5, v + ymax * 0.02, Form("%.1f", v));
    }
    TLatex hd; hd.SetNDC(); hd.SetTextFont(62); hd.SetTextSize(0.040); hd.SetTextAlign(12);
    hd.DrawLatex(0.12, 0.95, Form("#bf{Computation time per configuration:} %s", title.c_str()));
    TLatex sub; sub.SetNDC(); sub.SetTextFont(42); sub.SetTextSize(0.028); sub.SetTextAlign(12);
    sub.DrawLatex(0.12, 0.91, "mean wall-clock per 50000-event chunk (same threads within a scenario)");
    c->Print(outpdf.c_str());
    printf("  [Saved] %s\n", outpdf.c_str());
    delete c;
    delete h;
}
}  // namespace

void plot_timing(const char* csv = "output/timing/chunk_times.csv") {
    gStyle->SetOptStat(0);
    std::ifstream in(csv);
    if (!in) { printf("[plot_timing] CSV not found: %s\n", csv); return; }

    std::string line;
    std::getline(in, line);  // header
    std::map<std::string, std::map<std::string, Agg>> byBase;   // base -> preset -> agg
    // Overview groups are keyed "scheduler|kind" (kind = filt|nofilt) so all
    // members share the same thread count -> a fair per-preset comparison.
    std::map<std::string, std::map<std::string, Agg>> byGroup;

    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string f[5];
        for (int i = 0; i < 5 && std::getline(ss, f[i], ','); ++i) {}
        if (f[4].empty()) continue;
        const double wall = atof(f[4].c_str());
        const std::string kind = (f[2].find("nofilt") != std::string::npos) ? "nofilt" : "filt";
        byBase[f[2]][f[3]].sum += wall; byBase[f[2]][f[3]].n++;
        byGroup[f[0] + "|" + kind][f[3]].sum += wall; byGroup[f[0] + "|" + kind][f[3]].n++;
    }

    const std::string outDir = "output/plots/analysis";
    Mkdirs(outDir);

    for (const auto& kv : byBase) {
        DrawBars(kv.first, outDir + "/Timing_" + kv.first + ".pdf", PresetItems(), kv.second);
    }
    // Thread-consistent overviews: monolayer (HTCondor) and suspension (SLURM),
    // separately for the "with Al filter" and "without filter" bases.
    for (const auto& kv : byGroup) {
        const std::string sched = kv.first.substr(0, kv.first.find('|'));
        const std::string kind = kv.first.substr(kv.first.find('|') + 1);
        const std::string title = std::string(sched == "htcondor" ? "monolayer" : "suspension") +
            (kind == "filt" ? ", with Al filter" : ", without filter") +
            (sched == "htcondor" ? " (HTCondor)" : " (SLURM)");
        DrawBars(title, outDir + "/Timing_Overview_" + sched + "_" + kind + ".pdf", PresetItems(), kv.second);
    }

    printf("[plot_timing] bases=%zu groups=%zu\n", byBase.size(), byGroup.size());
}
