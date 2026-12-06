"""Optional differential test: pip install lightgbm numpy; pass score_rows binary."""

import logging
import pathlib
import subprocess
import sys
import tempfile
import lightgbm as lgb
import numpy as np

logging.basicConfig(level=logging.INFO)
logger = logging.getLogger(__name__)

binary = str(pathlib.Path(sys.argv[1]).resolve())
root = pathlib.Path(__file__).resolve().parents[1]
rng = np.random.default_rng(42)
with tempfile.TemporaryDirectory() as tmp:
    tmp = pathlib.Path(tmp)
    fixture = root / "models/movie_gbdt/v1/model.txt"
    rows = rng.normal(size=(1000, 32)).astype(np.float32)
    rows[::10, 29] = np.nan

    def compare(model_path, values):
        path = tmp / "rows.txt"
        np.savetxt(path, values, fmt="%.9g")
        actual = np.array(
            [
                float(v)
                for v in subprocess.check_output(
                    [binary, str(model_path), str(path)], text=True
                ).splitlines()
            ]
        )
        expected = lgb.Booster(model_file=str(model_path)).predict(
            values, num_threads=1
        )
        np.testing.assert_allclose(actual, expected, rtol=1e-12, atol=1e-12)
        logger.info("%s: %d rows match LightGBM", model_path.name, len(values))

    compare(fixture, rows)
    # Multiple boosting rounds and both NaN and zero-as-missing paths.
    train = rng.normal(size=(600, 4)).astype(np.float32)
    train[::5, 0] = np.nan
    train[::7, 1] = 0
    target = (np.nan_to_num(train[:, 0]) + train[:, 2] > 0).astype(int)
    for zero in [False, True]:
        model = lgb.train(
            {
                "objective": "binary",
                "verbosity": -1,
                "num_threads": 1,
                "num_leaves": 7,
                "zero_as_missing": zero,
            },
            lgb.Dataset(train, label=target),
            num_boost_round=15,
        )
        path = tmp / f"trained-{zero}.txt"
        model.save_model(str(path))
        compare(path, train)
