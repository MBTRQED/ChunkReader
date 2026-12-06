# ChunkReader

一个用 C++ 实现的**英语朗读语块切分 + 跟读计时**工具。

把英文文章切成符合换气习惯的「语块」，既能在终端里逐块跟读计时，也能输出 JSON 交给网页或 Python 界面渲染。

---

## 功能

| 模式 | 命令 | 说明 |
|---|---|---|
| JSON 输出 | `--json <文件>` | 输出语块结构，供前端消费 |
| 跟读计时 | `--read <文件>` | 逐块计时，结束后出报告 |
| 词性标注 | `--pos <文件>` | 输出 `word/TAG` |
| 语料统计 | `--stats <文件>` | 块长分布、词性分布 |
| 人名识别 | `--ner <文件>` | 识别人名，切块时不会把人名拆开 |
| 分数对拍 | `--logits <文件>` | 输出逐空隙分数，用于与 Python 对齐 |
| 单元测试 | `--test` | 41 个用例、89 项断言 |
| 规则模式 | `--rules` | 不加载模型，用于对照实验 |

通用选项：

- `-o <文件>`：把 JSON 直接写入文件（UTF-8 无 BOM）
- `--rules`：强制规则打分（模型缺失时也会自动降级）

---

## 快速开始

### 1. 编译

用 Visual Studio 2026 打开 `ChunkReader.vcxproj`，选择 `x64` + `Debug`，`Ctrl+Shift+B`。

或者命令行：

```powershell
msbuild ChunkReader.vcxproj /p:Configuration=Release /p:Platform=x64
```

### 2. 运行

```powershell
.\x64\Release\ChunkReader.exe --json data\sample.txt      # 打印 JSON
.\x64\Release\ChunkReader.exe --read data\sample.txt      # 跟读计时
.\x64\Release\ChunkReader.exe --test                      # 跑测试
```

### 3. 看网页版

```powershell
.\x64\Release\ChunkReader.exe --json data\sample.txt -o out.json
```

双击 `web\index.html`，把 `out.json` 拖进去。语块用荧光笔标出，支持计时与 WPM 统计。

页面还支持：

- **输入文稿**：直接粘贴英文段落，用内置规则即时切块（与引擎规则一致，不含模型打分与人名识别）
- **人名 / 引号开关**：分别控制两种着色
- **字号 A− / A+**：15–30 px 可调，设置会被记住
- **点词听读**：点任意单词听发音并查看离线释义

---

## 工作方式

```
文本 → 分词 → 断句 → 每个空隙打分 → 动态规划切块 → 语块
                      ↑
              规则打分 / 线性模型（149 维特征）
```

**切块用动态规划**，在「每块 2–9 词」的约束下最大化总分：

```
best[j] = max_{k} ( best[k] + gain(k, j) )
gain = score(gap) - breakCost
```

`breakCost` 让"有机会就断"不可行，只有明显值得断的位置才会断开。

**模型**是逻辑回归，149 维表层特征（功能词、标点类别、词形、长度分桶、代词/报告动词交叉等）。断点代价 `1.73 = log(0.85/0.15)`，与训练端阈值 0.85 等价。

---

## 目录结构

```
ChunkReader.vcxproj      项目文件
main.cpp                 参数解析与模式分发
text.h/.cpp              分词
chunk.h/.cpp             断句、打分、DP、文本重建
model.h/.cpp             模型加载与 149 维特征
pos.h/.cpp               词性标签定义
dict.h/.cpp              词典加载（14,913 条）
tagger.h/.cpp            词性标注
timer.h/.cpp             计时器状态机与会话
report.h/.cpp            终端报告
stats.h/.cpp             语料统计
ner.h/.cpp               人名识别（规则）
tests.cpp                单元测试
data/                    示例文本、功能词表、词典
models/gap_model.txt     模型权重（149 维，稀疏）
web/index.html           网页前端（单文件）
```

---

## 数据与模型

| 项 | 说明 |
|---|---|
| 训练语料 | Universal Dependencies English EWT |
| 训练样本 | 155,471 个词间空隙，正例率 5.26% |
| 模型 | 逻辑回归，149 维，纯 numpy 训练 40 秒 |
| 测试集 F1 | **0.498**（规则基线 0.404） |
| 非显式标记边界 | 0.206 → **0.312** |
| C++/Python 一致性 | 逐空隙最大误差 **0.000000** |

模型文件缺失时会自动降级为规则打分，程序不会崩溃。

---

## 测试

```powershell
.\x64\Release\ChunkReader.exe --test
```

覆盖分词、缩写合并、引号合并、数字冒号、断句、切块约束、文本重建、计时器状态机、词性标注与模型加载。

---

## 已知限制

- 模型只用表层特征，无标记定语从句仍难切准（非 cue 边界 F1 0.312）
- 词性来自"最常用标签"，兼类词会标错
- ASCII 引号嵌套有歧义，`'tis` 会被误判为开引号
- 小数点、千分位、日期中的句点尚未特殊处理
- 中文按字切分，未做中文分词
- 人名识别只覆盖「称谓 + 名字」和「句中两个大写专有名词」，句首单个名字不识别

---

## 环境

- Windows 10/11
- Visual Studio 2026（C++20）
- 编译选项必须包含 `/utf-8`（四个配置都要，否则中文字符串会报 C2001）
