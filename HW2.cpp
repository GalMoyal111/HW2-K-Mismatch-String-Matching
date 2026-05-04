#include <iostream>
#include <fstream>
#include <random>
#include <string>
#include <vector>
#include <set>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <iterator>
#include <chrono>
#include <cmath>
#include <array>
#include <memory>
#include <stdexcept>
#include <thread>


using namespace std;
using namespace std::chrono;
using std::array;
using std::make_unique;
using std::pair;
using std::string;
using std::unique_ptr;
using std::unordered_map;
using std::vector;

struct WordPositions {
    string word;
    vector<int> positions;
};

struct WordPositionsSet {
    string word;
    unordered_set<int> positions;
};

struct WordPositionsVec {
    string word;
    vector<int> positions;
};



static vector<vector<int>> foundPos;

// tree node structure - optimized for speed and memory
struct FastNode {
    int child[27]; 
    
    vector<pair<int, int>> endList;

    FastNode() {
		// fast initialization
        memset(child, -1, sizeof(child));
    }
};

// Global pool of tree nodes
static vector<FastNode> treePool;

void initFasttree() {
    treePool.clear();
	treePool.reserve(1000000); // allocate initial space
	treePool.emplace_back();   // root node
}




// -------------------- Prototypes --------------------
void createRandomText(const vector<string>& words, double sizeInMB, const string& filename, size_t wordLength);
string makeRandomUppercaseString(size_t length);
string makeWordWithErrors(const string& word, int K, mt19937& gen);
vector<string> generateSetOfWordsWithErrors(const vector<string>& queries, int K);
void generateText(double sizeInMB, const string& filename, int m, int k, int s, const vector<string>& queries);
inline bool matchesWithErrorsAt(const string& text, size_t pos, const string& word, int k);
vector<int> findWordWithErrors(const string& text, const string& word, int k);
vector<WordPositions> findSetWordsNaiveSearch(const string& text, const vector<string>& words, int k);
vector<string> getBinaryCombinations(int m, int k);
bool configMatchescombinations(const string& combo, const string& config);
vector<string> buildConfigurationsWeightedConfiguration(int M, int m, int k);
unordered_map<string, vector<pair<int, int>>> buildAllUniquePatternsPostings(const vector<string>& queries,const vector<string>& configurations);
void generateRandomQueriesToFile(const string& filename,int numQueries,int m, int k);
void insertPatternFast(const string& pattern, const vector<pair<int, int>>& postings);
void buildFastTreeFromPatterns(const unordered_map<string, vector<pair<int, int>>>& patternToPostings);
void dfsMatchFast(int nodeIdx, const string& text, int textIndex, int pos, const vector<string>& queries, int k, int m);
vector<WordPositionsSet> findSetWordsOnline(const vector<string>& queries, const string& text, const vector<string>& configurations, const unordered_map<string, vector<pair<int, int>>>& patternToPostings, int k);
void saveNaiveLocationsToFile(const vector<WordPositions>& locations,const string& filename);
void saveSetLocationsToFile(const vector<WordPositionsSet>& locations,const string& filename);
void saveTreeLocationsToFile(const vector<string>& queries,const vector<vector<int>>& foundPos,const string& filename);




// -------------------- MAIN --------------------
int main()
{
    int m = 18 + 1;                               // query size
    int k = static_cast<int>(ceil(0.4 * m));      // number of errors
    int s = 1000;                                 // set size 
    double sizeInMB = 100;                        // text size in MB
    string filename = "text.txt";
    int M = 8;

    //generateRandomQueriesToFile("queries.txt", 1000, m, k);

    // read queries from file
    vector<string> queries;
    ifstream qin("queries.txt");
    if (!qin) {
        cerr << "Error: cannot open queries file\n";
        exit(1);
    }
    string q;
    int sum = 0;
    while (qin >> q) {
        queries.push_back(q);
		sum += (int)q.size();
    }
	cout << "Average query length: " << (double)sum / queries.size() << "\n";


    // --- FLAGS ---
    int generateTextFlag = -1;
    int buildConfigurations = -1;
        
    int algorithm = 2;
    int testFlag = -1;

    vector<WordPositionsSet> test;


    if (buildConfigurations == 1) {
        vector<string> configs = buildConfigurationsWeightedConfiguration(M, m, k);
        ofstream Configurations("ConfigurationsM=8.txt");
        if (!Configurations) {
            cerr << "Error: cannot open ConfigurationsM=8.txt for writing\n";
            return 0;
        }

        for (const auto& cfg : configs) {
            Configurations << cfg << "\n";
        }
        Configurations.close();
    }



    // ---------------- Generate text file ----------------
    if (generateTextFlag == 1) {
        generateText(sizeInMB, filename, m, k, s, queries);
    }



    // ---------------- Select algorithm ----------------
    if (algorithm == 0) {
        // read text
        string text;
        {
            ifstream in(filename, ios::in | ios::binary);
            if (!in) {
                cerr << "Error: cannot open file " << filename << "\n";
                return 0;
            }
            text.assign(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
        }

        // Start timing
        auto start = high_resolution_clock::now();

        // --------------- Naive search ----------------
        cout << "Naive Search Results \n";
        vector<WordPositions> locations = findSetWordsNaiveSearch(text, queries, k);

        // End timing
        auto end = high_resolution_clock::now();
        duration<double> elapsed = end - start;

        ofstream results("results.txt", ios::app);
        if (!results) {
            cerr << "Error: cannot open results.txt for writing\n";
            return 0;
        }


        // Save Results
        ofstream resultsNaive("results.txt", ios::app);
        if (resultsNaive) {
            resultsNaive << "\n=== Naive Algorithm Run Results ===\n";
            resultsNaive << "Text size: " << sizeInMB << "M\n";
            resultsNaive << "Elapsed time: " << elapsed.count() << " seconds\n";
            resultsNaive.close();
        }

        // fill test for verification
        test.clear();
        for (const auto& wp : locations) {
            WordPositionsSet sset;
            sset.word = wp.word;
            sset.positions.insert(wp.positions.begin(), wp.positions.end());
            test.push_back(std::move(sset));
        }
        saveNaiveLocationsToFile(locations, "positions_naive.txt");   

    }



    if (algorithm == 1) {

        cout << "--- Algorithm 1: Online Map Search (Queries Only) ---\n";

        // 1. Load Text
        string text;
        {
            ifstream in(filename, ios::in | ios::binary);
            if (!in) { cerr << "Error opening text file\n"; return 0; }
            text.assign(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
        }
        cout << "Text loaded.\n";

        // 2. Load Configs 
        vector<string> configs;
        ifstream file("ConfigurationsM=8.txt");
        if (!file) { cerr << "Error opening configurations file\n"; return 0; }
        string line;
        while (getline(file, line)) if (!line.empty()) configs.push_back(line);
        file.close();


        // 3. Pre-processing (Pattern to Postings)
        unordered_map<string, vector<pair<int, int>>> patternToPostings =
            buildAllUniquePatternsPostings(queries, configs);
        cout << "Pattern mappings built.\n";

        auto start = high_resolution_clock::now();

        // 4. Run Online Search 
        vector<WordPositionsSet> locationsWeighted =
            findSetWordsOnline(queries, text, configs, patternToPostings, k);

        auto end = high_resolution_clock::now();
        duration<double> elapsed = end - start;

        // 5. Save Results
        ofstream results("results.txt", ios::app);
        if (results) {
            results << "\n=== Weighted Algo (Online, Query-Only Preprocessing) ===\n";
            results << "Text size: " << sizeInMB << "M\n";
            results << "Elapsed time: " << elapsed.count() << " seconds\n";
            results << "Number of configurations: " << configs.size() << "\n\n";
            results.close();
        }

        // For verification
        test = locationsWeighted;
        saveSetLocationsToFile(locationsWeighted, "positions_online.txt");
    }


    
    
    if (algorithm == 2) {
        cout << "\n--- Running Algorithm 2 (Optimized Static Tree) ---\n";

        // 1. Load Configs
        vector<string> configs;
        ifstream file("ConfigurationsM=8.txt");
        if (!file) { cerr << "Error opening configs\n"; return 0; }
        string line;
        while (getline(file, line)) if (!line.empty()) configs.push_back(line);
        file.close();

        
		// 2.Build Pattern to Postings
        unordered_map<string, vector<pair<int, int>>> patternToPostings = buildAllUniquePatternsPostings(queries, configs);

		// 3. Build Fast Tree
        cout << "Building Fast Tree...\n";
        buildFastTreeFromPatterns(patternToPostings);
        cout << "Tree built with " << treePool.size() << " nodes.\n";

		// 4. Load Text
        string text;
        ifstream in(filename, ios::in | ios::binary);
        if (!in) { cerr << "Error opening text\n"; return 0; }
        text.assign(istreambuf_iterator<char>(in), istreambuf_iterator<char>());

		// 5. Start Search
        foundPos.clear();
        foundPos.resize(queries.size());

        auto start = high_resolution_clock::now();

		// Main matching loop
        int limit = (int)text.size() - m;
        for (int pos = 0; pos < limit; ++pos) {
			// Start from root
            dfsMatchFast(0, text, pos, pos, queries, k, m);
        }

        auto end = high_resolution_clock::now();
        duration<double> elapsed = end - start;

		// 6. Output results
        cout << "Tree Search Elapsed: " << elapsed.count() << " seconds.\n";

        ofstream results("results.txt", ios::app);
        results << "\n=== Tree Algo (Static Optimization) ===\n";
        results << "Text size: " << sizeInMB << "M\n";
        results << "Elapsed time: " << elapsed.count() << " seconds\n";
        results.close();

        // ================== VERIFY WITH positions.txt (INSIDE MAIN) ==================
        cout << "\n===== Starting Position Verification =====\n";

        unordered_map<string, int> queryToId;
        for (int i = 0; i < queries.size(); ++i) {
            queryToId[queries[i]] = i;
        }

        ifstream posFile("positions.txt");
        if (!posFile) {
            cerr << "Error: cannot open positions file\n";
            return 0;
        }
        unordered_set<int> correctPositions;

        string lin;

        while (getline(posFile, lin)) {
            size_t pos = lin.find(':');
            if (pos == string::npos) continue;

            string numStr = lin.substr(pos + 1);
            int position = stoi(numStr);
            correctPositions.insert(position);
        }

        posFile.close();

        unordered_set<int> foundPositions;
        for (int qid = 0; qid < (int)queries.size(); ++qid) {
            for (int p : foundPos[qid]) {
                foundPositions.insert(p);
            }
        }
        vector<int> missing;
        for (int p : correctPositions) {
            if (foundPositions.find(p) == foundPositions.end()) missing.push_back(p);
        }
        cout << "===== Position Verification =====\n";
        cout << "Total correct positions in file: " << correctPositions.size() << "\n";
        cout << "Total found positions: " << foundPositions.size() << "\n\n";
        if (missing.empty()) {
            cout << "All correct positions were found.\n\n";
        }
        else {
            cout << "Missing positions (" << missing.size() << "): ";
            for (int p : missing) cout << p << " ";
            cout << "\n\n";
        }

        // ================== END VERIFY ==================
        saveTreeLocationsToFile(queries, foundPos, "positions_tree.txt");

    }
    


    // ---------------- Verification (your existing test) ----------------
    if (testFlag == 1) {
        ifstream in("positions.txt");
        if (!in) {
            cerr << "Error: cannot open positions.txt for verification.\n";
            cerr << "Tip: run once with generateTextFlag = 1 to create positions.txt.\n";
            return 0;
        }

        unordered_set<int> correctPositions;
        string line;

        while (getline(in, line)) {
            size_t pos = line.find(':');
            if (pos == string::npos) continue;

            string numStr = line.substr(pos + 1);
            int position = stoi(numStr);
            correctPositions.insert(position);
        }
        in.close();

        unordered_set<int> foundPositions;
        for (const auto& wp : test) {
            for (int p : wp.positions) foundPositions.insert(p);
        }

        vector<int> missing;
        for (int p : correctPositions) {
            if (foundPositions.find(p) == foundPositions.end()) missing.push_back(p);
        }

        cout << "===== Position Verification =====\n";
        cout << "Total correct positions in file: " << correctPositions.size() << "\n";
        cout << "Total found positions: " << foundPositions.size() << "\n\n";

        if (missing.empty()) {
            cout << "All correct positions were found.\n\n";
        }
        else {
            cout << "Missing positions (" << missing.size() << "): ";
            for (int p : missing) cout << p << " ";
            cout << "\n\n";
        }
    }

    return 0;
}









// =========================================================
//              SECTION 1: QUERY GENERATION
// =========================================================
string makeRandomUppercaseString(size_t length)
{
    static random_device rd;
    static mt19937 gen(rd());
    static uniform_int_distribution<int> dist('A', 'Z');

    string result(length, 'A');
    for (size_t i = 0; i < length; i++) {
        result[i] = static_cast<char>(dist(gen));
    }
    return result;
}

void generateRandomQueriesToFile(const string& filename,int numQueries,int m, int k) {

    const int minDiff = k + 1;
    
	// Limit attempts to avoid infinite loops
    const int maxAttemptsPerQuery = 20000;

    ofstream out(filename);
    if (!out) {
        cerr << "Error: cannot open " << filename << " for writing\n";
        return;
    }

    vector<string> accepted;
    accepted.reserve(numQueries);

    for (int i = 0; i < numQueries; ++i) {
        bool found = false;

        for (int attempt = 0; attempt < maxAttemptsPerQuery; ++attempt) {
            string q = makeRandomUppercaseString(static_cast<size_t>(m));

            bool ok = true;

			// Check Hamming distance
            for (const string& s : accepted) {
                int diff = 0;

				// Early exit if differences exceed minDiff
                for (int j = 0; j < m; ++j) {
                    if (q[j] != s[j]) {
                        ++diff;
						if (diff >= minDiff) break; // Early exit
                    }
                }

				// If not enough differences, reject
                if (diff < minDiff) {
					cout << "Rejected query: " << q << " (only " << diff << " diffs vs " << s << ")\n";
                    ok = false;
                    break;
                }
            }

            if (ok) {
                accepted.push_back(q);
                out << q << "\n";
                found = true;
                break;
            }
        }

        if (!found) {
            cerr << "Error: couldn't generate enough distinct queries with k="
                << k << " (need >= " << minDiff
                << " differing chars) after " << maxAttemptsPerQuery
                << " attempts. Generated " << accepted.size()
                << " queries.\n";
            break;
        }
    }

    out.close();
}





// =========================================================
//              SECTION 2: TEXT GENERATION
// =========================================================
void createRandomText(const vector<string>& words, double sizeInMB, const string& filename, size_t wordLength)
{
    size_t textSize = static_cast<size_t>(sizeInMB * 1024 * 1024);
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<int> letterDist('A', 'Z');

    size_t n = words.size();
    if (n == 0) {
        cerr << "No words provided.\n";
        return;
    }

    vector<pair<size_t, const string*>> placements;
    placements.reserve(n);

    while (placements.size() < n) {
        uniform_int_distribution<size_t> posDist(0, textSize - wordLength);
        size_t pos = posDist(gen);

		// check for overlap
        bool overlap = false;
        for (const auto& p : placements) {
            if (pos < p.first + wordLength && p.first < pos + wordLength) {
                overlap = true;
                break;
            }
        }

        if (!overlap) {
            placements.push_back({ pos, &words[placements.size()] });
        }
    }

	// sort placements by position
    sort(placements.begin(), placements.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });

    ofstream out(filename, ios::binary);
    if (!out) {
        cerr << "Error opening file " << filename << endl;
        return;
    }

    ofstream posOut("positions.txt");
    if (!posOut) {
        cerr << "Error creating positions file\n";
        return;
    }

    for (size_t i = 0; i < n; i++) {
        posOut << *placements[i].second << " : " << placements[i].first << "\n";
    }
    posOut.close();

    size_t currentPos = 0;
    size_t nextWordIndex = 0;
	// Fill text
    while (currentPos < textSize) {
        if (nextWordIndex < placements.size() && currentPos == placements[nextWordIndex].first) {
            const string& w = *placements[nextWordIndex].second;
            out.write(w.data(), wordLength);
            currentPos += wordLength;
            nextWordIndex++;
        }
        else {
            char c = static_cast<char>(letterDist(gen));
            out.write(&c, 1);
            currentPos++;
        }
    }

    out.close();
    cout << "File created successfully: " << filename << endl;
}

// Introduce up to K random character errors in the word
string makeWordWithErrors(const string& word, int K, mt19937& gen)
{
    string result = word;
    uniform_int_distribution<int> errorDist(0, K);
    uniform_int_distribution<int> posDist(0, (int)word.size() - 1);
    uniform_int_distribution<int> charDist('A', 'Z');

	// Determine number of errors
    int numErrors = errorDist(gen);
    for (int i = 0; i < numErrors; i++) {
        int pos = posDist(gen);
        char newChar = static_cast<char>(charDist(gen));
        result[pos] = newChar;
    }
    return result;
}

// Generate mutated words with errors
vector<string> generateSetOfWordsWithErrors(const vector<string>& queries, int K)
{
    vector<string> allWords;
    random_device rd;
    mt19937 gen(rd());

	// For each query, generate 6 mutated versions
    for (const string& original : queries) {
        for (int j = 0; j < 6; j++) {
            string mutated = makeWordWithErrors(original, K, gen);
            allWords.push_back(mutated);
        }
    }
    return allWords;
}

// Generate text file with words and their mutated versions
void generateText(double sizeInMB, const string& filename, int m, int k, int s, const vector<string>& queries)
{
    vector<string> words = generateSetOfWordsWithErrors(queries, k);
    words.insert(words.end(), queries.begin(), queries.end());
    createRandomText(words, sizeInMB, filename, (size_t)m);
    cout << "Generated text file: " << filename << " of size " << sizeInMB << " MB\n";
}





// =========================================================
//              SECTION 3: NAIVE ALGORITHM
// =========================================================
inline bool matchesWithErrorsAt(const string& text, size_t pos, const string& word, int k) 
{
    int errors = 0;
	// Compare characters
    for (size_t j = 0; j < word.size(); ++j) { 
        if (text[pos + j] != word[j]) {        
            if (++errors > k) return false;    
        }
    }
    return true;
}

vector<int> findWordWithErrors(const string& text, const string& word, int k)
{
    vector<int> positions;
    const size_t m = word.size();
	// Edge case
    if (m == 0 || text.size() < m) return positions;
	// Slide over text
    for (size_t i = 0; i + m <= text.size(); ++i) {
		// Check for match with errors
        if (matchesWithErrorsAt(text, i, word, k)) {
            positions.push_back(static_cast<int>(i));
        }
    }
    return positions;
}

vector<WordPositions> findSetWordsNaiveSearch(const string& text, const vector<string>& words, int k)
{
    vector<WordPositions> results;
    results.reserve(words.size());
	// For each word, find positions
    for (const string& word : words) {

        vector<int> positions = findWordWithErrors(text, word, k);
        results.push_back({ word, std::move(positions) });
    }
    return results;
}





// =========================================================
//      SECTION 4: ALGORITHM 1 (WEIGHTED / HASH MAP)
// =========================================================

// --- Configurations Helpers ---
vector<string> getBinaryCombinations(int m, int k)
{
    string s(m, '1');
    for (int i = 0; i < k; i++) s[i] = '0';
	// Generate all permutations
    vector<string> combinations;
    do {
        if (s[0] == '1') combinations.push_back(s);
    } while (next_permutation(s.begin(), s.end()));

    return combinations;
}

bool configMatchescombinations(const string& combo, const string& config)
{
    int figLen = (int)config.size();
    int cLen = (int)combo.size();
    if (cLen < figLen) return false;
	// Slide config over combo
    for (int i = 0; i <= cLen - figLen; i++) {
        bool match = true;
        for (int j = 0; j < figLen; j++) {
            if (config[j] == '1' && combo[i + j] != '1') {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

vector<string> buildConfigurationsWeightedConfiguration(int M, int m, int k)
{
    vector<string> combinations = getBinaryCombinations(m, k);

    vector<string> configurations;
    set<string> configSet;
	// Build initial configurations
    for (const auto& combo : combinations) {
        int onesCount = 0;
		// Find first M '1's
        for (int i = 0; i < (int)combo.size(); i++) {
            if (combo[i] == '1') {
                onesCount++;
                if (onesCount == M) {
                    string newConfig = combo.substr(0, i + 1);
                    configSet.insert(newConfig);
                    break;
                }
            }
        }
    }
	// Move to vector
    for (const auto& cfg : configSet) configurations.push_back(cfg);

    vector<string> reducedConfigurations;
	// Greedily select configurations
    while (!combinations.empty()) {
        int maxCover = 0;
        int maxIndex = 0;

        vector<vector<int>> coverage;
        coverage.reserve(configurations.size());
		// Evaluate coverage
        for (int ci = 0; ci < (int)configurations.size(); ci++) {
            const string& config = configurations[ci];
            vector<int> matchesIdx;
            matchesIdx.reserve(combinations.size());
			// Check which combinations are covered
            for (int bi = 0; bi < (int)combinations.size(); bi++) {
                if (configMatchescombinations(combinations[bi], config)) {
                    matchesIdx.push_back(bi);
                }
            }
			// Store coverage
            coverage.push_back(matchesIdx);
            if ((int)matchesIdx.size() > maxCover) {
                maxCover = (int)matchesIdx.size();
                maxIndex = ci;
            }
        }
		// Select best configuration
        reducedConfigurations.push_back(configurations[maxIndex]);
        configurations.erase(configurations.begin() + maxIndex);

        // remove covered combinations in reverse
        for (int i = (int)coverage[maxIndex].size() - 1; i >= 0; --i) {
            int idxToRemove = coverage[maxIndex][i];
            combinations.erase(combinations.begin() + idxToRemove);
        }
    }

    return reducedConfigurations;
}


// --- Core Logic ---
unordered_map<string, vector<pair<int, int>>> buildAllUniquePatternsPostings(const vector<string>& queries,const vector<string>& configurations){
    unordered_map<string, vector<pair<int, int>>> mp;
    const char placeholder = '$';

    if (queries.empty() || configurations.empty()) return mp;

    const int m = (int)queries[0].size();
	// Estimate size to reserve
    long long windowsPerQuery = 0;
    for (const auto& cfg : configurations) {
        int len = (int)cfg.size();
        if (len > 0 && len <= m) windowsPerQuery += (m - len + 1);
    }
    mp.reserve((size_t)min<long long>((long long)queries.size() * windowsPerQuery, 5'000'000LL));
	// Build patterns
    for (int qid = 0; qid < (int)queries.size(); ++qid) {
        const string& q = queries[qid];
		// For each configuration
        for (const string& cfg : configurations) {
            int len = (int)cfg.size();
            if (len <= 0 || len > m) continue;

            string pat(len, placeholder);
			// Slide over query
            for (int offset = 0; offset <= m - len; ++offset) {
                for (int j = 0; j < len; ++j) {
                    pat[j] = (cfg[j] == '1') ? q[offset + j] : placeholder;
                }

                mp[pat].push_back({ offset, qid });
            }
        }
    }

	// Remove duplicates
    for (auto& kv : mp) {
        auto& v = kv.second;
        sort(v.begin(), v.end());           
        v.erase(unique(v.begin(), v.end()), v.end());
        v.shrink_to_fit();
    }

    return mp;
}



vector<WordPositionsSet>
findSetWordsOnline(const vector<string>& queries,
    const string& text,
    const vector<string>& configurations,
    const unordered_map<string, vector<pair<int, int>>>& patternToPostings,
    int k)
{
    int n = (int)text.size();
    int m = (int)queries[0].size();
	// Initialize locations
    vector<WordPositionsSet> locations(queries.size());
    for (int i = 0; i < (int)queries.size(); ++i)
        locations[i].word = queries[i];

	// Precompute '1' positions for each configuration
    vector<vector<int>> cfgOnes(configurations.size());
    for (int c = 0; c < (int)configurations.size(); ++c) {
        for (int i = 0; i < (int)configurations[c].size(); ++i) {
            if (configurations[c][i] == '1')
                cfgOnes[c].push_back(i);
        }
    }

    string pat;

	// Main text scanning loop
    for (int pos = 0; pos + 1 < n; ++pos) {
		// For each configuration
        for (int c = 0; c < (int)configurations.size(); ++c) {
            int L = (int)configurations[c].size();
            if (pos + L > n) continue;

            const auto& ones = cfgOnes[c];

            // build pattern
            pat.assign(L, '$');
            for (int idx : ones)
                pat[idx] = text[pos + idx];

            auto it = patternToPostings.find(pat);
            if (it == patternToPostings.end()) continue;

            const auto& list = it->second;

			// verify candidates
            for (const auto& pr : list) {
                int offset = pr.first;
                int qid = pr.second;

                int start = pos - offset;
                if (start < 0 || start + m > n)
                    continue;

                // avoid duplicate verification
                auto insertResult = locations[qid].positions.insert(start);
                if (!insertResult.second)
                    continue;


                const string& q = queries[qid];
                int errors = 0;

                // early exit when errors > k
                for (int i = 0; i < m; ++i) {
                    if (text[start + i] != q[i]) {
                        if (++errors > k)
                            break;
                    }
                }
				// remove if too many errors
                if (errors > k)
                    locations[qid].positions.erase(start);
            }
        }
    }
    
    return locations;
}




// =========================================================
//          SECTION 4: ALGORITHM 2 (TREE)
// =========================================================
void insertPatternFast(const string& pattern, const vector<pair<int, int>>& postings) {
	int curr = 0; // start from root

    for (char ch : pattern) {
        int idx = (ch == '$') ? 26 : (ch - 'A');

        if (treePool[curr].child[idx] == -1) {
			// Create new node
            treePool[curr].child[idx] = (int)treePool.size();
            treePool.emplace_back();
        }
		// Move to child
        curr = treePool[curr].child[idx];
    }

	// At the end node, append postings
    treePool[curr].endList.insert(treePool[curr].endList.end(), postings.begin(), postings.end());
}

void buildFastTreeFromPatterns(const unordered_map<string, vector<pair<int, int>>>& patternToPostings) {
	initFasttree(); // Initialize tree with root node
	// Insert all patterns
    for (const auto& kv : patternToPostings) {
        const string& pattern = kv.first;
        const vector<pair<int, int>>& postings = kv.second;
        if (!pattern.empty()) {
            insertPatternFast(pattern, postings);
        }
    }
}

void dfsMatchFast(int nodeIdx, const string& text, int textIndex, int pos, const vector<string>& queries, int k, int m) {
	// Access current node
    const FastNode& node = treePool[nodeIdx];

	// 1. Process endList if present
    if (!node.endList.empty()) {
        for (const auto& pr : node.endList) {
            int offset = pr.first;
            int qid = pr.second;

			// Calculate start position in text
            int start = pos - offset;
            if (start < 0 || start + m >(int)text.size()) continue;


			// Count errors
            const string& q = queries[qid];
            int errors = 0;
            
            for (int i = 0; i < m; ++i) {
                if (text[start + i] != q[i]) {
                    errors++;
					if (errors > k) break; // early exit
                }
            }

            if (errors <= k) {
                foundPos[qid].push_back(start);
            }
        }
    }

	// 2. Stop condition
    if (textIndex >= (int)text.size()) return;

	// 3. Recursive on children
    char tc = text[textIndex];
    int idxLetter = (tc >= 'A' && tc <= 'Z') ? (tc - 'A') : -1;

	// Try to advance with actual letter
    if (idxLetter != -1) {
        int nextNode = node.child[idxLetter];
        if (nextNode != -1) {
            dfsMatchFast(nextNode, text, textIndex + 1, pos, queries, k, m);
        }
    }

	// Try to advance with wildcard
    int wildcardNode = node.child[26];
    if (wildcardNode != -1) {
        dfsMatchFast(wildcardNode, text, textIndex + 1, pos, queries, k, m);
    }
}




// ---------------------------------------------------------
//  Helper: save results of naive algorithm
// ---------------------------------------------------------
void saveNaiveLocationsToFile(const vector<WordPositions>& locations,
    const string& filename)
{
    ofstream out(filename);
    if (!out) {
        cerr << "Error: cannot open " << filename << " for writing\n";
        return;
    }

    for (const auto& wp : locations) {
        for (int pos : wp.positions) {
            out << wp.word << " : " << pos << "\n";
        }
    }
}

// ---------------------------------------------------------
//  Helper: save results of algorithms that use WordPositionsSet
//         (unordered_set<int> positions)
// ---------------------------------------------------------
void saveSetLocationsToFile(const vector<WordPositionsSet>& locations,
    const string& filename)
{
    ofstream out(filename);
    if (!out) {
        cerr << "Error: cannot open " << filename << " for writing\n";
        return;
    }

    for (const auto& wp : locations) {
        vector<int> posList(wp.positions.begin(), wp.positions.end());
        sort(posList.begin(), posList.end());

        for (int pos : posList) {
            out << wp.word << " : " << pos << "\n";
        }
    }
}

// ---------------------------------------------------------
//  Helper: save results of TREE algorithm (uses global foundPos)
// ---------------------------------------------------------
void saveTreeLocationsToFile(const vector<string>& queries,
    const vector<vector<int>>& foundPos,
    const string& filename)
{
    ofstream out(filename);
    if (!out) {
        cerr << "Error: cannot open " << filename << " for writing\n";
        return;
    }

    int Q = (int)queries.size();
    for (int qid = 0; qid < Q; ++qid) {
        const string& w = queries[qid];

        vector<int> posList = foundPos[qid];
        sort(posList.begin(), posList.end());
        posList.erase(unique(posList.begin(), posList.end()), posList.end());

        for (int pos : posList) {
            out << w << " : " << pos << "\n";
        }
    }
}
