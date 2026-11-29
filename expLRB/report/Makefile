# Makefile for the expLRB report.
#
#   make            build report.pdf (auto engine: pdflatex or lualatex)
#   make tables     regenerate tables/ from config/runs.conf + manifest.tsv
#   make clean      remove LaTeX intermediates (keep the PDF and figures)

.PHONY: all pdf tables clean

all: pdf

pdf:
	./build.sh

tables:
	python3 gen_tables.py

clean:
	rm -f report.aux report.log report.out report.toc report.bbl report.blg \
	      report.lof report.lot report.nav report.snm report.vrb
