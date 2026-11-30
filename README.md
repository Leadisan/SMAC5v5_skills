# SMAC5v5_skills

原生 StarCraft II（SMACv2 同族 5v5，难度 7）三族技能库与上下层协同演化代码。包含全部规则技能库、C++/Python 原生前推器、三族冻结部署、边感知神经策略（`rl_v3` Schema 3）及评测清单，支持克隆后直接复现最优实验结果。

## 最优结果（原生 SMACv2 5v5，难度 7）

| 种族 | 最优部署 | 代表成绩 |
|---|---|---|
| **神族（推荐）** | `k_kiteafter`（G） | 自然 2,900 局 **90.4%**；`nat1` 2,000 局 **90.7%**；`final5` 300 局 **88.7%**（266/300） |
| **神族（正式最高）** | `s2_len64` | `final4` 900 局 **90.0%**（810/900） |
| **神族（神经基座）** | `rl_v3` PPO-g10（纯 NumPy `.npz`） | `ppo_dev_eval` 300 局 **88.0%**（264/300）；`sh1` 前 600 局 **80.8%**（485/600） |
| **人族** | `join_line` | `B1–B3` 300 局 **87.7%**（263/300）；独立 300 局 **88.7%**；全新 600 局 **87.2%** |
| **虫族** | `refined_both`（基线 `forecast`） | `confirmation` 300 局 **65.3%**（196/300，同场 `forecast` 189/300） |

## 环境安装（Linux x86_64）

```bash
git clone https://github.com/Leadisan/SMAC5v5_skills.git
cd SMAC5v5_skills

# 1. 安装 StarCraft II 4.10 与 Python 3.10（若本机已有 SC2 4.10，可跳过并 export SC2PATH=/path/to/StarCraftII）
./install_sc2le.sh

# 2. 安装 SMACv2 技能适配器环境
./install_smac_skills.sh

# 3. 校验全部冻结 SHA-256 锁
python3 scripts/reproduce_best.py --verify-locks
```

> 若非 x86_64 环境无法直接加载预编译 `.so`，可运行 `./scripts/build_native_libs.sh` 从 `.cpp` 重新编译。

## 一键复现最优结果

可先加 `--episodes 2 --workers 1` 快速验证，再按 CPU 核数调大 `--workers` 跑完整面板：

```bash
# 神族最优 G (k_kiteafter) vs s2_len64（final5 300 局 / nat1 2,000 局）
python3 scripts/reproduce_best.py --race protoss --preset final5 --workers 8
python3 scripts/reproduce_best.py --race protoss --preset nat1 --workers 16

# 神族正式最高 s2_len64（final4 900 局）
python3 scripts/reproduce_best.py --race protoss --preset final4 --workers 16

# 神族 Schema 3 神经策略 PPO-g10（纯 NumPy，无需 GPU）
python3 scripts/reproduce_best.py --race protoss --preset rl_v3_g10 --episodes 300

# 人族最优 join_line（B1-B3 300 局）
python3 scripts/reproduce_best.py --race terran --preset formal_B --workers 8

# 虫族最优 refined_both vs forecast（confirmation 300 局）
python3 scripts/reproduce_best.py --race zerg --preset dual_confirm --workers 8
```

## 目录结构

- `SMAC_skills/`：基础规则技能库（`skills/current`、历史对照库、`tree_skills`、`medivac_tree`）与 SC2 适配器
- `smacv2/` & `patches/`：已打 `visible-rows-v2` 补丁的 SMACv2 环境与地图
- `hierarchical_coevolution/` & `skill_evolution/`：上下层协同演化与技能学习源码
- `artifacts/`：三族冻结技能源码、C++ 前推库（`.cpp`/`.so`）、决策树、评测清单与 `rl_v3` 权重（`.npz`）
- `scripts/reproduce_best.py`：统一复现与 SHA-256 校验入口
