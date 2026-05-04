# HW2-K-Mismatch-String-Matching

## Project Overview
This project extends approximate string matching with **k mismatches** by implementing and comparing multiple advanced approaches on large-scale data (100MB text).

Unlike Homework 1, this project focuses on **scalability and algorithmic trade-offs**, including cases where theoretically advanced methods may perform worse in practice.

---

## Implemented Algorithms

1. **Naive Search**  
   A baseline algorithm that checks every position in the text.  
   Serves as a reference for correctness and performance comparison.

2. **Weighted MCS (Online – Query-Based Preprocessing)**  
   Builds configurations only from queries and performs online matching using hash-based structures.

3. **Tree-Based Algorithm (Static Optimization)**  
   Constructs a **compact trie-like structure** for efficient matching:
   - Uses a custom optimized node (`FastNode`)
   - Supports wildcard matching (`$`)
   - Enables fast traversal and early pruning

---

## Key Parameters
- Word length: `m = 19` :contentReference[oaicite:0]{index=0}  
- Allowed mismatches: `k = 8` :contentReference[oaicite:1]{index=1}  
- Configuration parameter: `M = 8` :contentReference[oaicite:2]{index=2}  
- Text size: `100MB` :contentReference[oaicite:3]{index=3}  
- Number of queries: ~1000  

---

## Performance Results

| Algorithm                      | Runtime (seconds) | Relative Performance |
|--------------------------------|------------------|---------------------|
| Naive                          | ~1199 sec        | 1x                  |
| Tree-Based                     | ~393 sec         | ~3x faster          |
| Weighted MCS (Online)          | ~20641 sec       | ~17x slower         |

Results extracted from actual execution logs :contentReference[oaicite:4]{index=4}  

---

## Key Insights

### Tree-Based Approach
- Achieves significant improvement over naive search  
- Avoids scanning full words repeatedly  
- Efficient due to shared prefixes and early pruning  

### MCS (Weighted / Online)
- Performs poorly in this setup  
- Generated **1094 configurations**, most with length ~17 :contentReference[oaicite:5]{index=5}  
- Configuration length is too close to query length → minimal pruning  
- Overhead outweighs benefits  

This demonstrates an important lesson:  
**Better theoretical methods do not always translate to better practical performance.**
