// Headless HBST visual place recognition demo (replication helper, not part of upstream).
//
// Uses the 10 KITTI frames shipped with srrg_hbst_examples (test_images/image_XX.pgm) and the
// same feature pipeline as the upstream examples (FAST keypoints + ORB 256-bit descriptors).
//
//  Part A - sequential VPR (what examples/score_images does, without the GUI):
//           every image i queries the HBST database holding images 0..i-1 and is then added.
//           Consecutive KITTI frames overlap most, so the best reference must be image i-1 -
//           except image_09.pgm, which is a byte-identical copy of image_00.pgm in the upstream
//           test set (a loop closure): there the best reference must be image 00 with ratio 1.
//  Part B - relocalization: all 10 images are in the database; each is queried with a perturbed
//           copy (brightness/contrast change, Gaussian noise, 6 px shift). Top-1 must be itself.
//           The first BF_QUERIES queries are also run with exhaustive brute-force (popcount)
//           Hamming nearest-neighbour matching for a speed / match-count comparison (the HBST paper's main claim: much faster search with
//           a moderate loss of matches).
//  Part C - serialization: the database is written to disk, read back and re-queried.
//
// Prints "[demo] hbst_vpr_demo RESULT: PASS" (exit 0) or "... FAIL" (exit 1).
#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include <opencv2/core/core.hpp>
#include <opencv2/features2d/features2d.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc/imgproc.hpp>

#include <srrg_hbst/types/binary_tree.hpp>

typedef srrg_hbst::BinaryTree256<size_t> Tree;
typedef std::chrono::steady_clock Clock;

static double ms(const Clock::time_point& a, const Clock::time_point& b) {
  return std::chrono::duration<double, std::milli>(b - a).count();
}

struct Features {
  std::vector<cv::KeyPoint> keypoints;
  cv::Mat descriptors;
};

static Features extract(const cv::Mat& image) {
  static cv::Ptr<cv::FeatureDetector> detector       = cv::FastFeatureDetector::create();
  static cv::Ptr<cv::DescriptorExtractor> extractor  = cv::ORB::create();
  Features f;
  detector->detect(image, f.keypoints);
  extractor->compute(image, f.keypoints, f.descriptors);
  return f;
}

static Tree::MatchableVector toMatchables(const cv::Mat& descriptors, const size_t image_id) {
  std::vector<size_t> indices(descriptors.rows);
  for (size_t k = 0; k < indices.size(); ++k) {
    indices[k] = k;
  }
  return Tree::getMatchables(descriptors, indices, image_id);
}

static void freeMatchables(Tree::MatchableVector& m) {
  for (Tree::Matchable* p : m) {
    delete p;
  }
  m.clear();
}

static cv::Mat perturb(const cv::Mat& image, cv::RNG& rng) {
  cv::Mat out;
  image.convertTo(out, CV_32F, 0.8, 20.0); // contrast / brightness change
  cv::Mat noise(image.size(), CV_32F);
  rng.fill(noise, cv::RNG::NORMAL, 0.0, 4.0); // sensor noise
  out += noise;
  cv::Mat shifted;
  const cv::Mat T = (cv::Mat_<double>(2, 3) << 1, 0, 6, 0, 1, 3); // 6 px / 3 px shift
  cv::warpAffine(out, shifted, T, image.size(), cv::INTER_LINEAR, cv::BORDER_REFLECT);
  shifted.convertTo(out, CV_8U);
  return out;
}

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  if (argc < 2) {
    std::cerr << "usage: hbst_vpr_demo /path/to/test_images [output.hbst]" << std::endl;
    return 2;
  }
  const std::string folder  = argv[1];
  const std::string db_path = argc > 2 ? argv[2] : "/tmp/hbst_demo_database.hbst";
  const size_t N            = 10;
  const uint32_t max_dist   = 25; // same threshold as the upstream examples

  std::vector<cv::Mat> images;
  std::vector<Features> features;
  for (size_t i = 0; i < N; ++i) {
    char name[32];
    std::snprintf(name, sizeof(name), "image_%02zu.pgm", i);
    cv::Mat im = cv::imread(folder + "/" + name, cv::IMREAD_GRAYSCALE);
    if (im.empty()) {
      std::printf("[demo] ERROR: cannot read %s/%s\n", folder.c_str(), name);
      std::printf("[demo] RESULT: FAIL\n");
      return 1;
    }
    images.push_back(im);
    features.push_back(extract(im));
    std::printf("[demo] image %02zu: %dx%d, %d ORB descriptors\n",
                i, im.cols, im.rows, features.back().descriptors.rows);
  }

  // ---------------------------------------------------------------- Part A
  std::printf("\n[demo] Part A: sequential place recognition (query, then add)\n");
  size_t a_correct = 0;
  double a_query_ms = 0, a_add_ms = 0;
  {
    Tree database;
    for (size_t i = 0; i < N; ++i) {
      Tree::MatchableVector m = toMatchables(features[i].descriptors, i);
      if (i > 0) {
        const auto t0 = Clock::now();
        const Tree::ScoreVector scores = database.getScorePerImage(m, true, max_dist);
        const auto t1 = Clock::now();
        a_query_ms += ms(t0, t1);
        const size_t expected = i == N - 1 ? 0 : i - 1; // image_09 == image_00 (loop closure)
        const bool ok = !scores.empty() && scores.front().identifier_reference == expected;
        a_correct += ok;
        char second[64] = "2nd -";
        if (scores.size() > 1) {
          std::snprintf(second, sizeof(second), "2nd %02lu (ratio %.3f)",
                        (unsigned long)scores[1].identifier_reference, scores[1].matching_ratio);
        }
        std::printf("[demo]   query %02zu -> best ref %02lu (ratio %.3f, %lu matches), %s  %s\n",
                    i, (unsigned long)scores[0].identifier_reference, scores[0].matching_ratio,
                    (unsigned long)scores[0].number_of_matches, second, ok ? "OK" : "MISS");
      }
      const auto t0 = Clock::now();
      database.add(m, srrg_hbst::SplittingStrategy::SplitEven); // tree takes ownership
      a_add_ms += ms(t0, Clock::now());
    }
    std::printf("[demo]   Part A: %zu/%zu queries matched the expected reference "
                "(previous frame, loop closure 09->00); "
                "mean query %.2f ms, mean add %.2f ms\n",
                a_correct, N - 1, a_query_ms / (N - 1), a_add_ms / N);
  }

  // ---------------------------------------------------------------- Part B
  std::printf("\n[demo] Part B: relocalization of perturbed queries in the full database\n");
  Tree database;
  for (size_t i = 0; i < N; ++i) {
    Tree::MatchableVector m = toMatchables(features[i].descriptors, i);
    database.add(m, srrg_hbst::SplittingStrategy::SplitEven);
  }
  cv::RNG rng(42);
  std::vector<Features> queries;
  for (size_t i = 0; i < N; ++i) {
    queries.push_back(extract(perturb(images[i], rng)));
  }
  cv::Mat all_train;
  std::vector<int> train_image_of_row;
  for (size_t i = 0; i < N; ++i) {
    all_train.push_back(features[i].descriptors);
    train_image_of_row.insert(train_image_of_row.end(), features[i].descriptors.rows, (int)i);
  }
  const size_t BF_QUERIES = N; // brute force: ~0.7 s per query (7.5k x 77k descriptors)
  double hbst_ms_bf_subset = 0;
  size_t b_correct = 0, bf_correct = 0;
  double hbst_ms = 0, bf_ms = 0;
  size_t hbst_matches_total = 0, bf_matches_total = 0;
  for (size_t i = 0; i < N; ++i) {
    Tree::MatchableVector q = toMatchables(queries[i].descriptors, 100 + i);
    auto t0 = Clock::now();
    const Tree::ScoreVector scores = database.getScorePerImage(q, true, max_dist);
    auto t1 = Clock::now();
    const double hbst_query_ms = ms(t0, t1);
    hbst_ms += hbst_query_ms;
    if (i < BF_QUERIES) {
      hbst_ms_bf_subset += ms(t0, t1);
    }
    // image_09 == image_00: either of the two identical places is a correct answer
    auto same_place = [N](size_t a, size_t b) {
      return a == b || (a % (N - 1) == 0 && b % (N - 1) == 0);
    };
    const bool ok = same_place(scores.front().identifier_reference, i);
    b_correct += ok;
    const size_t hbst_matches_i = ok ? scores.front().number_of_matches : 0;
    freeMatchables(q);
    if (i >= BF_QUERIES) {
      std::printf("[demo]   query %02zu': HBST top-1 %02lu (ratio %.3f, %4lu matches, %.1f ms) %s\n",
                  i, (unsigned long)scores.front().identifier_reference,
                  scores.front().matching_ratio, (unsigned long)scores.front().number_of_matches,
                  hbst_query_ms, ok ? "OK" : "MISS");
      continue;
    }
    hbst_matches_total += hbst_matches_i;

    // brute force: exhaustive nearest neighbour (popcount Hamming) over all database
    // descriptors, one vote per query descriptor for the image of its NN if distance < 25
    t0 = Clock::now();
    std::vector<size_t> votes(N, 0);
    const cv::Mat& qd = queries[i].descriptors;
    for (int r = 0; r < qd.rows; ++r) {
      const uint64_t* a = qd.ptr<uint64_t>(r);
      int best_d = 257, best_row = -1;
      for (int t = 0; t < all_train.rows; ++t) {
        const uint64_t* b = all_train.ptr<uint64_t>(t);
        const int d = __builtin_popcountll(a[0] ^ b[0]) + __builtin_popcountll(a[1] ^ b[1]) +
                      __builtin_popcountll(a[2] ^ b[2]) + __builtin_popcountll(a[3] ^ b[3]);
        if (d < best_d) {
          best_d   = d;
          best_row = t;
        }
      }
      if (best_row >= 0 && best_d < (int)max_dist) {
        ++votes[train_image_of_row[best_row]];
      }
    }
    t1 = Clock::now();
    bf_ms += ms(t0, t1);
    size_t best = 0;
    for (size_t k = 1; k < N; ++k) {
      if (votes[k] > votes[best]) {
        best = k;
      }
    }
    bf_correct += same_place(best, i);
    const size_t bf_votes_i = (i % (N - 1) == 0) ? votes[0] + votes[N - 1] : votes[i];
    bf_matches_total += bf_votes_i;
    std::printf("[demo]   query %02zu': HBST top-1 %02lu (ratio %.3f, %4lu matches, %.1f ms) %s | "
                "brute-force top-1 %02zu (%4zu NN matches, %.1f ms)\n",
                i, (unsigned long)scores.front().identifier_reference, scores.front().matching_ratio,
                (unsigned long)scores.front().number_of_matches, hbst_query_ms, ok ? "OK" : "MISS",
                best, bf_votes_i, ms(t0, t1));
  }
  const double speedup = bf_ms / std::max(1e-9, hbst_ms_bf_subset);
  std::printf("[demo]   Part B: HBST top-1 %zu/%zu (mean query %.2f ms); on the same %zu queries: "
              "brute force top-1 %zu/%zu, mean query HBST %.2f ms vs brute force %.1f ms "
              "(speed-up x%.0f), correct-place matches HBST %zu vs brute force %zu (%.0f%%)\n",
              b_correct, N, hbst_ms / N, BF_QUERIES, bf_correct, BF_QUERIES,
              hbst_ms_bf_subset / BF_QUERIES, bf_ms / BF_QUERIES, speedup,
              hbst_matches_total, bf_matches_total,
              100.0 * hbst_matches_total / std::max<size_t>(1, bf_matches_total));

  // ---------------------------------------------------------------- Part C
  std::printf("\n[demo] Part C: write / read database (%s)\n", db_path.c_str());
  bool c_ok = database.write(db_path);
  Tree loaded;
  c_ok = c_ok && loaded.read(db_path) && loaded.size() == N;
  size_t c_correct = 0;
  if (c_ok) {
    for (size_t i = 0; i < N; ++i) {
      Tree::MatchableVector q = toMatchables(queries[i].descriptors, 100 + i);
      const Tree::ScoreVector s1 = database.getScorePerImage(q, true, max_dist);
      const Tree::ScoreVector s2 = loaded.getScorePerImage(q, true, max_dist);
      c_correct += s2.front().identifier_reference == s1.front().identifier_reference &&
                   s2.front().number_of_matches == s1.front().number_of_matches;
      freeMatchables(q);
    }
  }
  std::printf("[demo]   Part C: database reloaded with %zu images, %zu/%zu queries give identical "
              "top-1 results\n", loaded.size(), c_correct, N);
  loaded.clear(true);
  database.clear(true);

  const bool pass = a_correct == N - 1 && b_correct == N && c_ok && c_correct == N;
  std::printf("\n[demo] SUMMARY: sequential+loop closure %zu/%zu, relocalization %zu/%zu "
              "(brute force %zu/%zu), serialization %zu/%zu, HBST speed-up over brute force x%.0f\n",
              a_correct, N - 1, b_correct, N, bf_correct, BF_QUERIES, c_correct, N, speedup);
  std::printf("[demo] hbst_vpr_demo RESULT: %s\n", pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}
