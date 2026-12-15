# Glossary: Turkish names kept for compatibility

These names are read by scripts, the site or stored runs, so they are not renamed. The English meaning:

| Name | Kind | Meaning |
|---|---|---|
| `araclar/` | folder | tools (scripts) |
| `sonuclar/` | folder | results |
| `geometri/` | folder | geometry (mesh scripts) |
| `web3d_uygulama/` | folder | 3D web application (three.js viewer) |
| `simulator_arayuzleri/` | folder | simulator interfaces (study of other cell viewers) |
| `kod/` | folder | code |
| `istatistik.csv` | output | statistics (long bone; dental writes `statistics.csv`) |
| `kesit_eleman.bin` | output | section elements: element maps of three central sections (long bone) |
| `uz_yerdegistirme.txt` | output | end displacement (long bone) |
| `derleme_bilgisi.txt` | output | build information |
| `kosu_log.txt` | output | run log |
| `model_bilgi.h` | mesh header | model information: mesh constants of a long-bone mesh (dental: `model_info.h`) |
| `CLAES_HEIGELE_BASMA_POZITIF` | compile flag | Claes-Heigele with compression positive (the Claes sign convention) |
| `MECHANOBIO_UZERINE_YAZ` | environment variable | mechanobio: overwrite (allow a run into a folder that already holds results) |
| `orijinal` / `claes` | script argument | original / Claes sign convention (`kosu_hazirla.sh`) |
| `--kallus-boyu`, `--cikti`, `--etiket` | script flags | callus length, output, label |
| `ortam.sh` | script | environment (CalculiX and gmsh paths) |
| `kosu_hazirla.sh` | script | prepare a run (folder and build) |
| `gorsellestir.py` | script | visualize (figures, GIFs) |
| `karsilastir.py` | script | compare |
| `gunluk_kosu.sh`, `iki_kosu.sh`, `dort_kosu.sh`, `ek_kosu.sh` | scripts | daily run, two runs, four runs, extra run |
| `ilk_gun_test.sh` | script | first-day test |
| `hucre3b_*` | scripts | cell 3D (cell viewer data and packages) |
| `kallus3b_derle.py` | script | callus 3D: build the viewer data |
| `analiz_coklu.py` | script | multiple analysis (several runs) |
| `uzun_kemik_geometri.py` | script | long-bone geometry |
