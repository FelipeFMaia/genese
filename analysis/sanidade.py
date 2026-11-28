#!/usr/bin/env python3
# =============================================================================
# sanidade.py — Verificador de sanidade de UMA rodada de evolução (genese-evolve / genese-evolve-gpu)
# -----------------------------------------------------------------------------
# Por que existe: em 27/11 as rodadas de "corpo fixo" (CF) correram 4 horas com o corpo
# sendo apagado pelas mutações (24 de 25 indivíduos com 0 voxels já na geração 50) e
# ninguém viu, porque só se olhava a nota. Este script olha a rodada por dentro
# (log.csv, config.txt e as populações salvas) e devolve, para cada verificação:
#   OK     — tudo certo;
#   AVISO  — estranho, merece olhar humano, mas não para nada;
#   FALHA  — a rodada está quebrada; o vigia (experiments/vigia.sh) para a fila.
#
# Os limites foram calibrados nas rodadas cegas do terreno (TR_s12–s14, TR0_s12, TR_p11),
# que são sabidamente sãs (27/11):
#   - fração de válidos numa população salva: mínimo 0,36 (TR_s14; o A1, corpo inviável
#     que o AFPO não descarta, chega a ocupar 16 de 25 vagas);
#   - taxa de simulações inválidas em janelas de 10 gerações: máximo 0,08;
#   - mediana <= 0: até 48 gerações no total (TR_s14), por causa do mesmo A1.
#
# Uso:  python3 analysis/sanidade.py runs/<rodada> [--controle runs/<rodada_controle>] [--md5 experiments/x.md5] [--quieto]
# Saída: uma linha por verificação; código de saída 0 = OK, 1 = há AVISO, 2 = há FALHA.
# Só lê arquivos: nunca altera a rodada.
# =============================================================================
import argparse, csv, glob, hashlib, json, math, os, re, shutil, subprocess, sys, time

OK, AVISO, FALHA = 0, 1, 2
NOMES = {OK: "OK", AVISO: "AVISO", FALHA: "FALHA"}


class Relatorio:
    """Acumula os resultados das verificações e o pior nível encontrado."""
    def __init__(self, quieto):
        self.linhas, self.pior, self.quieto = [], OK, quieto

    def add(self, nivel, nome, msg):
        self.pior = max(self.pior, nivel)
        if nivel > OK or not self.quieto:
            self.linhas.append(f"[{NOMES[nivel]}] {nome}: {msg}")


def ler_config(d):
    """config.txt (chave=valor) → dicionário."""
    cfg = {}
    p = os.path.join(d, "config.txt")
    if os.path.exists(p):
        for l in open(p, errors="replace"):
            if "=" in l:
                k, v = l.rstrip("\n").split("=", 1)
                cfg[k] = v
    return cfg


def ler_log(d):
    """log.csv → lista de dicionários (linhas incompletas da última escrita são descartadas)."""
    p = os.path.join(d, "log.csv")
    if not os.path.exists(p):
        return [], None
    with open(p, errors="replace") as f:
        texto = f.read()
    if "\0" in texto:
        return None, "log.csv com bytes NUL (arquivo corrompido, típico de queda da máquina)"
    linhas = texto.splitlines()
    if not linhas:
        return [], None
    cab = linhas[0].split(",")
    rows = []
    for l in linhas[1:]:
        c = l.split(",")
        if len(c) == len(cab):
            rows.append(dict(zip(cab, c)))
    return rows, None


def f(x, padrao=0.0):
    try:
        return float(x)
    except (TypeError, ValueError):
        return padrao


def taxa_invalidas(rows, ini, fim):
    """Simulações inválidas por avaliação entre as linhas ini e fim (colunas cumulativas)."""
    if fim <= ini or "invalid_sims" not in rows[0]:
        return None
    dinv = f(rows[fim]["invalid_sims"]) - f(rows[ini]["invalid_sims"])
    dev = f(rows[fim]["evaluations"]) - f(rows[ini]["evaluations"])
    return dinv / dev if dev > 0 else None


def processo_vivo(nome):
    """A rodada ainda tem processo? (procura '--name <nome> ' na linha de comando)."""
    r = subprocess.run(["pgrep", "-f", "--", f"--name {nome}( |$)"], capture_output=True, text=True)
    return r.returncode == 0


def md5_arquivo(p):
    h = hashlib.md5()
    with open(p, "rb") as fh:
        for b in iter(lambda: fh.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def verificar(d, controle=None, md5file=None, quieto=False):
    rel = Relatorio(quieto)
    nome = os.path.basename(os.path.normpath(d))
    cfg = ler_config(d)

    # ---------------------------------------------------------------- 1. config.txt
    if not cfg:
        rel.add(FALHA, "config", "config.txt ausente ou vazio")
        return rel
    pop = int(f(cfg.get("pop"), 0)) or None
    gens = int(f(cfg.get("gens"), 0)) or None
    brain_on = cfg.get("brainOn") == "1"
    fixed = cfg.get("fixedBody") == "1"
    rel.add(OK, "config", f"pop={pop} gens={gens} cérebro={'sim' if brain_on else 'não'} corpo_fixo={'sim' if fixed else 'não'}")

    # executável: o md5 gravado tem de ser o do congelado da campanha
    if md5file and os.path.exists(md5file):
        esperado = None
        for l in open(md5file):
            partes = l.split()
            if len(partes) == 2 and "genese-evolve" in partes[1]:
                esperado = partes[0]
        exe = cfg.get("exeMd5")
        if esperado and exe and exe != esperado:
            rel.add(FALHA, "executável", f"exeMd5 {exe} ≠ congelado {esperado} ({md5file})")
        elif esperado and exe:
            rel.add(OK, "executável", f"exeMd5 confere ({exe[:8]})")
        elif esperado:
            rel.add(AVISO, "executável", "config.txt sem exeMd5")

    # ---------------------------------------------------------------- 2. log.csv
    rows, erro = ler_log(d)
    if erro:
        rel.add(FALHA, "log", erro)
        return rel
    if not rows:
        rel.add(AVISO, "log", "log.csv ainda sem gerações")
        return rel
    g = [int(f(r["generation"], -1)) for r in rows]
    if g != list(range(g[0], g[0] + len(g))) or g[0] != 0:
        rel.add(FALHA, "log", f"gerações fora de sequência (começa em {g[0]}, {len(g)} linhas, última {g[-1]})")
    # NaN/inf em qualquer coluna numérica
    ruins = [(r["generation"], k) for r in rows for k, v in r.items()
             if v.strip().lower() in ("nan", "-nan", "inf", "-inf")]
    if ruins:
        rel.add(FALHA, "log", f"NaN/inf no log.csv (ex.: geração {ruins[0][0]}, coluna {ruins[0][1]})")
    ult = rows[-1]
    gen = int(f(ult["generation"]))

    # mediana <= 0 por muitas gerações seguidas = população morta
    seq = mx = 0
    for r in rows[10:]:
        seq = seq + 1 if f(r["median"]) <= 0 else 0
        mx = max(mx, seq)
    if mx >= 30:
        rel.add(FALHA, "mediana", f"mediana <= 0 por {mx} gerações seguidas (população morta?)")
    elif mx >= 10:
        rel.add(AVISO, "mediana", f"mediana <= 0 por {mx} gerações seguidas")
    else:
        rel.add(OK, "mediana", f"maior sequência com mediana <= 0: {mx}")

    # taxa de inválidas nas últimas 10 gerações (e contra o controle na mesma janela)
    if len(rows) > 10:
        t = taxa_invalidas(rows, len(rows) - 11, len(rows) - 1)
        if t is not None:
            tc = None
            if controle:
                rc, _ = ler_log(controle)
                if rc and len(rc) >= len(rows):
                    tc = taxa_invalidas(rc, len(rows) - 11, len(rows) - 1)
            txt = f"{t:.3f} das avaliações nas últimas 10 gerações" + (f" (controle {tc:.3f})" if tc is not None else "")
            if t > 0.25:
                rel.add(FALHA, "inválidas", txt)
            elif t > 0.12 or (tc is not None and tc > 0 and t > 3 * tc and t > 0.05):
                rel.add(AVISO, "inválidas", txt)
            else:
                rel.add(OK, "inválidas", txt)
    nan_exp = f(ult.get("inv_nan")) + f(ult.get("inv_explosao"))
    if nan_exp > 20:
        rel.add(FALHA, "física", f"{nan_exp:.0f} simulações com NaN/explosão numérica")
    elif nan_exp > 5:
        rel.add(AVISO, "física", f"{nan_exp:.0f} simulações com NaN/explosão numérica")

    # geração 0 igual à do controle (o cérebro nasce mudo: tem de dar o mesmo que o cego)
    if controle and not fixed:
        rc, _ = ler_log(controle)
        if rc:
            cols = ["best", "mean", "median", "best_voxels", "best_muscles"]
            if any(rows[0].get(c) != rc[0].get(c) for c in cols):
                rel.add(AVISO, "geração 0", "difere da geração 0 do controle (" +
                        ", ".join(f"{c} {rows[0].get(c)}×{rc[0].get(c)}" for c in cols if rows[0].get(c) != rc[0].get(c)) + ")")
            else:
                rel.add(OK, "geração 0", "idêntica à do controle")

    # travamento: processo vivo e o log parado há muito tempo
    idade = time.time() - os.path.getmtime(os.path.join(d, "log.csv"))
    seg = [f(rows[i]["seconds"]) - f(rows[i - 1]["seconds"]) for i in range(1, len(rows))] if "seconds" in rows[0] else []
    tipico = sorted(seg)[len(seg) // 2] if seg else 60.0
    vivo = processo_vivo(nome)
    if vivo and idade > max(900, 10 * tipico):
        rel.add(FALHA, "travamento", f"processo vivo, mas o log.csv não muda há {idade/60:.0f} min (típico {tipico:.0f} s/geração)")
    if not vivo and gens and gen < gens - 1:
        rel.add(AVISO, "processo", f"sem processo e a rodada parou na geração {gen} de {gens}")

    # ---------------------------------------------------------------- 3. populações salvas
    snaps = sorted(glob.glob(os.path.join(d, "population_g*.jsonl")))
    if not snaps:
        rel.add(AVISO, "população", "nenhuma população salva (use --save-pop-at para a sanidade ver o interior)")
    base = None  # (voxels, músculos, osso) da geração 0, para o corpo fixo
    origens_vistas = set()
    for p in snaps:
        rot = os.path.basename(p)
        try:
            L = [json.loads(l) for l in open(p) if l.strip()]
        except (json.JSONDecodeError, UnicodeDecodeError) as e:
            rel.add(FALHA, "população", f"{rot} ilegível ({e.__class__.__name__}): corrompido?")
            continue
        if pop and len(L) != pop:
            rel.add(FALHA, "população", f"{rot} tem {len(L)} indivíduos (esperado {pop})")
        nv = sum(1 for x in L if x.get("valid"))
        frac = nv / len(L) if L else 0
        zero = sum(1 for x in L if x.get("voxels", 1) == 0)
        if frac < 0.25:
            rel.add(FALHA, "válidos", f"{rot}: só {nv}/{len(L)} válidos (TR sãs: mínimo 0,36)")
        elif frac < 0.5:
            rel.add(AVISO, "válidos", f"{rot}: {nv}/{len(L)} válidos")
        if not fixed and zero > (2 * len(L)) // 3:
            rel.add(AVISO, "corpos vazios", f"{rot}: {zero}/{len(L)} sem voxels (A1?)")
        for x in L:
            origens_vistas.add(x.get("origin", ""))
        # corpo fixo: TODO indivíduo precisa ter exatamente o corpo da geração 0
        if fixed:
            corpos = {(x.get("voxels"), x.get("muscles"), x.get("rigid")) for x in L}
            if base is None:
                base = corpos
                if len(base) != 1:
                    rel.add(FALHA, "corpo fixo", f"{rot}: a geração inicial já tem {len(base)} corpos diferentes")
            elif corpos != base:
                rel.add(FALHA, "corpo fixo", f"{rot}: corpo mudou — {sorted(corpos)[:4]} ≠ {sorted(base)}")
            proib = {o for o in (x.get("origin", "") for x in L) if "corpo" in o and o != "corpo fixo" or "imigr" in o}
            if proib:
                rel.add(FALHA, "corpo fixo", f"{rot}: origens proibidas no corpo fixo: {sorted(proib)}")
        # cérebro: o bloco tem de existir em todo genoma (e só nas rodadas com cérebro)
        com_cerebro = sum(1 for x in L if "brain" in x.get("genome", {}))
        if brain_on and com_cerebro != len(L):
            rel.add(FALHA, "cérebro", f"{rot}: {len(L) - com_cerebro} genomas sem o bloco do cérebro")
        if not brain_on and com_cerebro:
            rel.add(FALHA, "cérebro", f"{rot}: {com_cerebro} genomas COM cérebro numa rodada cega")
    if snaps:
        rel.add(OK, "população", f"{len(snaps)} populações salvas conferidas (última {os.path.basename(snaps[-1])})")
    if brain_on and gen >= 30 and snaps and not any("cérebro" in o for o in origens_vistas):
        rel.add(AVISO, "cérebro", "nenhuma mutação de cérebro nas populações salvas depois de 30 gerações")

    # ---------------------------------------------------------------- 4. máquina
    livre = shutil.disk_usage(d).free / 1e9
    if livre < 5:
        rel.add(FALHA, "disco", f"só {livre:.1f} GB livres")
    elif livre < 20:
        rel.add(AVISO, "disco", f"{livre:.1f} GB livres")
    try:
        t = subprocess.run(["nvidia-smi", "--query-gpu=temperature.gpu", "--format=csv,noheader"],
                           capture_output=True, text=True, timeout=20)
        if t.returncode == 0 and t.stdout.strip():
            temp = int(t.stdout.split()[0])
            if temp >= 90:
                rel.add(AVISO, "GPU", f"temperatura {temp} °C")
    except (OSError, subprocess.SubprocessError, ValueError):
        pass
    return rel


def main():
    ap = argparse.ArgumentParser(description="Sanidade de uma rodada (só leitura).")
    ap.add_argument("rodada")
    ap.add_argument("--controle")
    ap.add_argument("--md5")
    ap.add_argument("--quieto", action="store_true", help="imprime só AVISO e FALHA")
    a = ap.parse_args()
    rel = verificar(a.rodada, a.controle, a.md5, a.quieto)
    print(f"== {os.path.basename(os.path.normpath(a.rodada))}: {NOMES[rel.pior]}")
    for l in rel.linhas:
        print("  " + l)
    sys.exit(rel.pior)


if __name__ == "__main__":
    main()
