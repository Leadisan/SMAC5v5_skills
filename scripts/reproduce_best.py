#!/usr/bin/env python3
"""Unified reproduction runner for SMACv2 5v5 optimal skill deployments.

Examples:
  # 1. Verify all SHA-256 frozen source locks (and SC2 4.10 binary)
  python3 scripts/reproduce_best.py --verify-locks

  # 2. Fast end-to-end smoke check (2 episodes) for Protoss best G (k_kiteafter)
  python3 scripts/reproduce_best.py --race protoss --preset final5 --episodes 2 --workers 1

  # 3. Reproduce Protoss best G (k_kiteafter) vs s2_len64 on final5 (3 x 100 = 300 formal games)
  python3 scripts/reproduce_best.py --race protoss --preset final5 --workers 8

  # 4. Reproduce Protoss best G (k_kiteafter) on nat1 (2,000 natural games, 90.7%)
  python3 scripts/reproduce_best.py --race protoss --preset nat1 --workers 16

  # 5. Reproduce Protoss highest formal batch s2_len64 on final4 (3 x 300 = 900 formal games, 90.0%)
  python3 scripts/reproduce_best.py --race protoss --preset final4 --workers 16

  # 6. Reproduce Protoss rl_v3 Schema 3 PPO gen-10 neural policy (pure NumPy inference)
  python3 scripts/reproduce_best.py --race protoss --preset rl_v3_g10 --episodes 10

  # 7. Reproduce Terran frozen best (join_line, 87.7% on B1-B3)
  python3 scripts/reproduce_best.py --race terran --preset formal_B --workers 8

  # 8. Reproduce Zerg dual-track best (refined_both vs forecast, 196/300 = 65.3% on confirmation)
  python3 scripts/reproduce_best.py --race zerg --preset dual_confirm --workers 8
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ADAPTER_PY = ROOT / "SMAC_skills/sc2_skill_adapter/.venv/bin/python"
SC2_DEFAULT = ROOT / "StarCraftII"


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def clean_env() -> dict:
    env = os.environ.copy()
    for k in ("http_proxy", "https_proxy", "HTTP_PROXY", "HTTPS_PROXY", "all_proxy", "ALL_PROXY"):
        env.pop(k, None)
    env["no_proxy"] = "127.0.0.1,localhost"
    env["NO_PROXY"] = "127.0.0.1,localhost"
    env["PYTHONNOUSERSITE"] = "1"
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    env["OPENBLAS_NUM_THREADS"] = "1"
    env["OMP_NUM_THREADS"] = "1"
    env["MKL_NUM_THREADS"] = "1"
    env["SC2PATH"] = str(SC2_DEFAULT)
    return env


def ensure_sc2(require_sc2: bool = True) -> Path:
    sc2_bin = SC2_DEFAULT / "Versions/Base75689/SC2_x64"
    if sc2_bin.is_file():
        return SC2_DEFAULT
    ext = os.environ.get("SC2PATH", "").strip()
    if ext:
        ext_path = Path(ext).expanduser().resolve()
        if (ext_path / "Versions/Base75689/SC2_x64").is_file() and not SC2_DEFAULT.exists():
            SC2_DEFAULT.symlink_to(ext_path)
            print(f"[setup] Linked SC2PATH -> {SC2_DEFAULT} -> {ext_path}", flush=True)
            return SC2_DEFAULT
    if require_sc2:
        raise SystemExit(
            f"ERROR: StarCraft II 4.10 Linux binary not found at {sc2_bin}.\n"
            "Run ./install_sc2le.sh first, or export SC2PATH=/path/to/StarCraftII."
        )
    return SC2_DEFAULT


def resolve_python() -> Path:
    if ADAPTER_PY.is_file():
        return ADAPTER_PY
    raise SystemExit(
        f"ERROR: Adapter Python environment not found at {ADAPTER_PY}.\n"
        "Run ./install_smac_skills.sh first."
    )


def verify_locks(check_sc2: bool = True) -> None:
    print("=== Verifying frozen SHA-256 source & manifest locks ===")
    # 1. Protoss G (k_kiteafter) & s2_len64 & final4/final5
    p_trials = ROOT / "artifacts/protoss95_glm_20261125/trials"
    for arm_name in ("k_kiteafter", "s2_len64", "hold_combat", "forward_model"):
        arm = json.loads((p_trials / "arms" / f"{arm_name}.json").read_text())
        checked = 0
        for rel, expected in arm["sources"].items():
            if rel.startswith("StarCraftII/") and not check_sc2:
                continue
            p = ROOT / rel
            if not p.is_file():
                raise SystemExit(f"MISSING locked file for {arm_name}: {rel}")
            actual = sha256(p)
            if actual != expected:
                raise SystemExit(f"SHA MISMATCH for {arm_name} -> {rel}: {actual} != {expected}")
            checked += 1
        print(f"  [PASS] Protoss arm '{arm_name}': {checked} locked files verified")

    for freeze_name in ("final4", "final5"):
        lock = json.loads((p_trials / "freezes" / f"{freeze_name}.json").read_text())
        for pan, h in lock["panels"].items():
            assert sha256(p_trials / "manifests" / f"{pan}.json") == h, f"Panel hash mismatch: {pan}"
        for arm, h in lock["arms"].items():
            assert sha256(p_trials / "arms" / f"{arm}.json") == h, f"Arm hash mismatch: {arm}"
        print(f"  [PASS] Protoss freeze '{freeze_name}': panels & arms verified")

    # 2. Terran join_line
    t_lock = json.loads((ROOT / "artifacts/cycle_20261122/terran/locks/join_line.json").read_text())
    for rel, expected in t_lock.items():
        actual = sha256(ROOT / rel)
        assert actual == expected, f"Terran SHA mismatch: {rel}"
    print(f"  [PASS] Terran incumbent 'join_line': {len(t_lock)} locked files verified")

    # 3. Zerg forecast & dual_track refined_both
    z_dir = ROOT / "artifacts/races_20261121/zerg"
    z_lock = json.loads((z_dir / "freeze_R2.json").read_text())["sha256"]
    for rel, expected in z_lock.items():
        assert sha256(z_dir / rel) == expected, f"Zerg forecast SHA mismatch: {rel}"
    print(f"  [PASS] Zerg incumbent 'forecast': {len(z_lock)} locked files verified")

    zd_dir = ROOT / "artifacts/dual_track_20261122/zerg"
    zd_lock = json.loads((zd_dir / "freeze.json").read_text())["hashes"]
    for rel, expected in zd_lock.items():
        assert sha256((zd_dir / rel).resolve()) == expected, f"Zerg dual_track SHA mismatch: {rel}"
    print(f"  [PASS] Zerg dual_track 'refined_both': {len(zd_lock)} locked files verified")

    # 4. Patched SMACv2
    smac_src = ROOT / "smacv2/smacv2/env/starcraft2/starcraft2.py"
    expected_smac = "c057257ee7d154cabd9edab4251394b5e746364a6ecedf14d3ade0d9cad81594"
    assert sha256(smac_src) == expected_smac, "Patched SMACv2 source hash mismatch!"
    print("  [PASS] Patched SMACv2 observation source verified")


def summarize_protoss(splits, arms, first, last):
    trials = ROOT / "artifacts/protoss95_glm_20261125/trials"
    print("\n=== Protoss Summary ===")
    for arm in arms:
        wins = losses = draws = total = 0
        for s in splits:
            m = json.loads((trials / "manifests" / f"{s}.json").read_text())
            hi = min(last, len(m["episodes"]))
            for i in range(first, hi + 1):
                home = trials / "games" / s / arm / f"{i:03d}"
                comp = home / "complete.json"
                if not comp.is_file():
                    continue
                att = json.loads(comp.read_text())["attempt"]
                res = json.loads((home / str(att) / "result.json").read_text())
                out = res["episode"]["outcome"]
                total += 1
                if out == "win":
                    wins += 1
                elif out == "loss":
                    losses += 1
                else:
                    draws += 1
        pct = 100.0 * wins / total if total else 0.0
        print(f"  {arm:16s}: {wins}/{total} wins ({pct:.2f}%), losses={losses}, draws={draws}")


def run_protoss(py: Path, preset: str, episodes: int, workers: int):
    trials = ROOT / "artifacts/protoss95_glm_20261125/trials"
    env = clean_env()
    env["TMPDIR"] = str(trials / "tmp")
    (trials / "tmp").mkdir(parents=True, exist_ok=True)

    if preset == "rl_v3_g10":
        weights = ROOT / "artifacts/protoss95_glm_20261125/rl_v3/runs/ppo_s3/g10/model.npz"
        manifest = trials / "manifests/ppo_dev_eval.json"
        count = episodes if episodes > 0 else 300
        out_dir = ROOT / "artifacts/protoss95_glm_20261125/rl_v3/runs/repro_eval_g10"
        idx = 1
        while out_dir.exists():
            out_dir = ROOT / f"artifacts/protoss95_glm_20261125/rl_v3/runs/repro_eval_g10_{idx}"
            idx += 1
        cmd = [
            str(py),
            str(trials / "rlv3_eval_manifest.py"),
            "--weights", str(weights),
            "--manifest", str(manifest),
            "--output", str(out_dir),
            "--first", "0",
            "--count", str(count),
            "--mode", "combat_after_muster",
        ]
        print("[run]", " ".join(cmd), flush=True)
        subprocess.run(cmd, cwd=str(ROOT), env=env, check=True)
        return

    presets = {
        "final5": (["test10", "test11", "test12"], ["k_kiteafter", "s2_len64"], 100, "final5"),
        "final4": (["big1", "big2", "big3"], ["s2_len64", "hold_combat"], 300, "final4"),
        "nat1": (["nat1"], ["k_kiteafter", "s2_len64"], 2000, None),
        "sh2": (["sh2"], ["k_kiteafter", "s2_len64"], 1864, None),
        "dev1": (["dev1"], ["k_kiteafter"], 200, None),
    }
    if preset not in presets:
        raise SystemExit(f"Unknown Protoss preset: {preset}. Choose from {list(presets) + ['rl_v3_g10']}")

    splits, arms, default_n, freeze = presets[preset]
    if episodes > 0:
        # When running a small subset/smoke test, only take first split for speed
        splits = splits[:1]
        last = min(episodes, default_n)
    else:
        last = default_n

    cmd = [
        str(py),
        str(trials / "run.py"),
        "play",
        ",".join(splits),
        ",".join(arms),
        str(workers),
        "1",
        str(last),
    ]
    if freeze:
        cmd.append(freeze)
    print("[run]", " ".join(cmd), flush=True)
    subprocess.run(cmd, cwd=str(trials), env=env, check=True)
    summarize_protoss(splits, arms, 1, last)


def summarize_terran(splits, arm, last):
    t_dir = ROOT / "artifacts/cycle_20261122/terran"
    wins = losses = draws = total = 0
    for s in splits:
        for i in range(1, last + 1):
            p = t_dir / "games" / s / arm / f"{i:03d}" / "result.json"
            if not p.is_file():
                continue
            out = json.loads(p.read_text())["outcome"]
            total += 1
            if out == "win":
                wins += 1
            elif out == "loss":
                losses += 1
            else:
                draws += 1
    pct = 100.0 * wins / total if total else 0.0
    print(f"\n=== Terran Summary ({arm}) ===\n  {wins}/{total} wins ({pct:.2f}%), losses={losses}, draws={draws}")


def run_terran(py: Path, preset: str, episodes: int, workers: int):
    t_dir = ROOT / "artifacts/cycle_20261122/terran"
    env = clean_env()
    (t_dir / "tmp").mkdir(parents=True, exist_ok=True)
    presets = {
        "formal_B": (["B1", "B2", "B3"], "join_line", 100),
        "formal_A": (["A1", "A2", "A3"], "join_line", 100),
        "dev": (["D"], "join_line", 96),
    }
    if preset not in presets:
        raise SystemExit(f"Unknown Terran preset: {preset}. Choose from {list(presets)}")
    splits, arm, default_n = presets[preset]
    if episodes > 0:
        splits = splits[:1]
        last = min(episodes, default_n)
    else:
        last = default_n

    inline = (
        "import sys, concurrent.futures as cf\n"
        f"sys.path.insert(0, {str(t_dir)!r})\n"
        "import run as tr\n"
        f"tr.arm_lock({arm!r})\n"
        f"jobs = [(s, {arm!r}, i) for s in {splits!r} for i in range(1, {last + 1})]\n"
        f"with cf.ProcessPoolExecutor({workers}) as ex:\n"
        "    list(ex.map(tr.run, jobs))\n"
        "print('Terran jobs finished:', len(jobs))\n"
    )
    print(f"[run] Terran {arm} on splits={splits} episodes=1..{last} workers={workers}", flush=True)
    subprocess.run([str(py), "-c", inline], cwd=str(t_dir), env=env, check=True)
    summarize_terran(splits, arm, last)


def summarize_zerg(base_dir: Path, split: str, arms, count: int):
    print("\n=== Zerg Summary ===")
    for arm in arms:
        wins = losses = draws = total = 0
        for i in range(count):
            p = base_dir / "games" / split / arm / f"{i:03d}" / "result.json"
            if not p.is_file():
                continue
            out = json.loads(p.read_text())["outcome"]
            total += 1
            if out == "win":
                wins += 1
            elif out == "loss":
                losses += 1
            else:
                draws += 1
        pct = 100.0 * wins / total if total else 0.0
        print(f"  {arm:16s}: {wins}/{total} wins ({pct:.2f}%), losses={losses}, draws={draws}")


def run_zerg(py: Path, preset: str, episodes: int, workers: int):
    env = clean_env()
    if preset == "dual_confirm":
        zd_dir = ROOT / "artifacts/dual_track_20261122/zerg"
        (zd_dir / "tmp").mkdir(parents=True, exist_ok=True)
        arms = ["forecast", "refined_both"]
        count = min(episodes, 300) if episodes > 0 else 300
        inline = (
            "import sys\n"
            "sys.dont_write_bytecode = True\n"
            f"sys.path.insert(0, {str(zd_dir)!r})\n"
            "import run_dual as rd\n"
            "freeze = rd.native.read(rd.HERE / 'freeze.json')\n"
            "assert all(rd.sha(rd.HERE / p) == h for p, h in freeze['hashes'].items())\n"
            f"jobs = [('confirmation', a, i) for i in range({count}) for a in {arms!r} "
            "if not (rd.native.gpath('confirmation', a, i) / 'result.json').exists()]\n"
            "chunks = [jobs[k:k+6] for k in range(0, len(jobs), 6)]\n"
            f"with rd.ProcessPoolExecutor(min({workers}, len(chunks)) or 1) as pool:\n"
            "    list(pool.map(rd.group, chunks))\n"
            "print('Zerg dual_confirm jobs finished:', len(jobs))\n"
        )
        print(f"[run] Zerg dual_confirm arms={arms} episodes=0..{count-1} workers={workers}", flush=True)
        subprocess.run([str(py), "-c", inline], cwd=str(zd_dir), env=env, check=True)
        summarize_zerg(zd_dir, "confirmation", arms, count)
    elif preset == "forecast_testB":
        z_dir = ROOT / "artifacts/races_20261121/zerg"
        (z_dir / "tmp").mkdir(parents=True, exist_ok=True)
        count = min(episodes, 300) if episodes > 0 else 300
        cmd = [str(py), str(z_dir / "run.py"), "run", "testB", "forecast", "0", str(count), str(workers)]
        print("[run]", " ".join(cmd), flush=True)
        subprocess.run(cmd, cwd=str(z_dir), env=env, check=True)
        summarize_zerg(z_dir, "testB", ["forecast"], count)
    else:
        raise SystemExit(f"Unknown Zerg preset: {preset}. Choose from ['dual_confirm', 'forecast_testB']")


def main():
    parser = argparse.ArgumentParser(
        description="Reproduce optimal SMACv2 5v5 skill library results across Protoss, Terran, and Zerg.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    parser.add_argument("--verify-locks", action="store_true", help="Verify all frozen SHA-256 locks and exit")
    parser.add_argument("--skip-sc2-hash", action="store_true", help="Skip checking SC2_x64 hash during --verify-locks")
    parser.add_argument("--race", choices=["protoss", "terran", "zerg"], help="Race to evaluate")
    parser.add_argument("--preset", help="Preset panel/arm (protoss: final5/final4/nat1/sh2/dev1/rl_v3_g10; terran: formal_B/formal_A/dev; zerg: dual_confirm/forecast_testB)")
    parser.add_argument("--episodes", type=int, default=0, help="Limit episodes (e.g., 2 for quick smoke test; 0 = full panel)")
    parser.add_argument("--workers", type=int, default=4, help="Parallel SC2 worker processes (default: 4)")
    args = parser.parse_args()

    if args.verify_locks:
        if not args.skip_sc2_hash:
            ensure_sc2(require_sc2=True)
        verify_locks(check_sc2=not args.skip_sc2_hash)
        if not args.race:
            return

    if not args.race:
        parser.print_help()
        return

    ensure_sc2(require_sc2=True)
    py = resolve_python()

    default_presets = {"protoss": "final5", "terran": "formal_B", "zerg": "dual_confirm"}
    preset = args.preset or default_presets[args.race]

    if args.race == "protoss":
        run_protoss(py, preset, args.episodes, args.workers)
    elif args.race == "terran":
        run_terran(py, preset, args.episodes, args.workers)
    elif args.race == "zerg":
        run_zerg(py, preset, args.episodes, args.workers)


if __name__ == "__main__":
    main()
