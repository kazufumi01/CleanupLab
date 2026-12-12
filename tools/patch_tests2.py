p = 'test/dsp_test.cpp'; s = open(p).read()
anchor = 'static void gateCalib()\n{'
add = '''static void resoExplore()
{
    int mi = 0; for (int i = 0; i < (int) missions().size(); ++i) if (juce::String (missions()[(size_t) i].code) == "3-1") mi = i;
    struct Row { float cost; float rem, over; char cfg[120]; };
    for (auto [seed, var] : { std::pair<uint32_t, int> { 1, 0 }, { 2, 2 } })
    {
        auto sp = makeMissionDirt (mi, seed);
        std::vector<Row> rows;
        for (float depth : { 80.0f, 100.0f })
         for (float thr : { 2.0f, 4.0f, 6.0f })
          for (float range : { 9.0f, 12.0f, 18.0f })
           for (float atk : { 1.0f, 3.0f })
            for (float rel : { 40.0f, 80.0f })
             for (float sm : { 0.0f, 0.25f })
              for (int band = 0; band < 2; ++band)
              {
                  ChainParams rp; auto& q = rp.reso;
                  q.on = true; q.depth = depth; q.thrDb = thr; q.rangeDb = range; q.atkMs = atk; q.relMs = rel; q.smoothOct = sm;
                  q.loHz = band == 0 ? 1000.0f : 1300.0f; q.hiHz = band == 0 ? 8000.0f : 6000.0f;
                  auto r = runReso (sp, rp, var, 6.0);
                  Row row { r.remainPct / 35.0f + r.overcutDb / 0.6f, r.remainPct, r.overcutDb, "" };
                  std::snprintf (row.cfg, sizeof row.cfg, "d%.0f thr%.0f rng%.0f atk%.0f rel%.0f sm%.2f band%d", depth, thr, range, atk, rel, sm, band);
                  rows.push_back (row);
              }
        std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.cost < b.cost; });
        std::printf ("seed%u var%d top:\\n", seed, var);
        for (int i = 0; i < 8; ++i) std::printf ("  %-50s remain %3.0f%% over %.2f\\n", rows[(size_t) i].cfg, rows[(size_t) i].rem, rows[(size_t) i].over);
        float minRem = 999; for (auto& r : rows) if (r.over <= 0.6f) minRem = std::min (minRem, r.rem);
        std::printf ("  lowest remain with over <= 0.6: %.0f%%\\n", minRem);
    }
}

'''
s = s.replace(anchor, add + anchor, 1)
s = s.replace('    if (std::getenv ("CL_RESO")) { resoCalib(); return 0; }', '    if (std::getenv ("CL_RESO")) { resoCalib(); return 0; }\n    if (std::getenv ("CL_RESO2")) { resoExplore(); return 0; }', 1)
open(p, 'w').write(s)
print('ok')
