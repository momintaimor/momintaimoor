from pathlib import Path
import json
import os
import random
import subprocess
import tempfile
import unittest

BASE = Path(__file__).resolve().parents[1]
DEFAULT_BINARY = BASE / "bin" / ("minidb.exe" if os.name == "nt" else "minidb")
BINARY = Path(os.environ.get("MINIDB_BIN", DEFAULT_BINARY)).resolve()


def run(*args, status=0, stdout=None, stdin=None):
    p = subprocess.run([str(BINARY), *map(str, args)], input=stdin,
                       capture_output=True, text=True, encoding="utf-8", timeout=30)
    assert p.returncode == status, (p.args, p.returncode, p.stdout, p.stderr)
    if stdout is not None:
        assert p.stdout == stdout, (p.stdout, stdout)
    return p


class MiniDBIntegration(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.database = Path(self.temp.name) / "test.mdb"

    def stats(self):
        return json.loads(run(self.database, "stats").stdout)

    def test_persist_reopen_in_separate_process(self):
        run(self.database, "put", "course", "Computer Systems")
        run(self.database, "get", "course", stdout="Computer Systems\n")
        run(self.database, "scan", "course", stdout="Computer Systems\n")

    def test_last_write_and_tombstone(self):
        run(self.database, "put", "course", "old")
        run(self.database, "put", "course", "updated")
        run(self.database, "get", "course", stdout="updated\n")
        run(self.database, "del", "course")
        with self.subTest(path="indexed"):
            run(self.database, "get", "course", status=3)
        with self.subTest(path="sequential"):
            run(self.database, "scan", "course", status=3)
        self.assertEqual((self.stats()["keys"], self.stats()["records"]), (0, 3))

    def test_incomplete_header_recovery(self):
        run(self.database, "put", "course", "complete")
        before = self.database.stat().st_size
        with self.database.open("ab") as out:
            out.write(b"MDB")
        p=run(self.database, "get", "course", stdout="complete\n")
        self.assertIn("Recovered 3 incomplete tail bytes", p.stderr)
        self.assertEqual(self.database.stat().st_size, before)

    def test_incomplete_data_recovery_then_append(self):
        run(self.database, "put", "a", "survives")
        run(self.database, "put", "b", "not yet committed")
        self.database.write_bytes(self.database.read_bytes()[:-4])
        self.assertGreater(self.stats()["recovered_bytes"], 12)
        run(self.database, "get", "a", stdout="survives\n")
        run(self.database, "get", "b", status=3)
        run(self.database, "put", "b", "later commit")
        run(self.database, "get", "b", stdout="later commit\n")

    def test_complete_checksum_corruption_does_not_truncate(self):
        run(self.database, "put", "a", "survives")
        run(self.database, "put", "b", "corruptible")
        data = bytearray(self.database.read_bytes())
        data[-1] ^= 1
        self.database.write_bytes(data)
        p=run(self.database, "stats", status=1)
        self.assertIn("checksum mismatch", p.stderr)
        self.assertEqual(self.database.read_bytes(), bytes(data))

    def test_length_header_damage_fails_safe(self):
        run(self.database, "put", "course", "complete")
        data = bytearray(self.database.read_bytes())
        data[4] ^= 16
        self.database.write_bytes(data)
        p=run(self.database, "stats", status=1)
        self.assertIn("header checksum mismatch", p.stderr)
        self.assertEqual(self.database.read_bytes(), bytes(data))

    def test_empty_value_and_validation(self):
        run(self.database, "put", "key", "")
        run(self.database, "get", "key", stdout="\n")
        run(self.database, "put", "", "value", status=1)
        run(self.database, "put", "a"*1025, "value", status=1)
        self.assertEqual(self.stats()["records"], 1)

    def test_sql_mutations_and_apostrophes(self):
        run(self.database, "sql", "INSERT INTO kv VALUES ('name', 'O''Brien');", stdout="1 row inserted\n")
        run(self.database, "sql", "select value FROM kv where key = 'name';", stdout="'O''Brien'\n")
        run(self.database, "sql", "UPDATE kv SET value = 'Nia' WHERE key = 'name';", stdout="1 row updated\n")
        run(self.database, "sql", "SELECT * FROM kv;", stdout="'name'\t'Nia'\n")
        run(self.database, "sql", "DELETE FROM kv WHERE key = 'name';", stdout="1 row deleted\n")
        run(self.database, "sql", "SELECT value FROM kv WHERE key = 'name';", stdout="0 rows\n")

    def test_sql_bad_statements_do_not_change_data(self):
        run(self.database, "put", "a", "original")
        for sql in ("UPDATE kv SET value='bad' WHERE key='a'; junk",
                    "INSERT INTO kv VALUES ('a','duplicate')",
                    "DELETE FROM kv",
                    "UPDATE kv SET value='bad' WHERE key='unclosed"):
            with self.subTest(sql=sql):
                run(self.database, "sql", sql, status=1)
        run(self.database, "get", "a", stdout="original\n")
        self.assertEqual(self.stats()["records"], 1)

    def test_index_and_scan_against_seeded_model(self):
        rand=random.Random(2027)
        model={}
        for _ in range(30):
            key=f"key-{rand.randrange(9)}"
            if rand.random()<.3:
                model.pop(key,None)
                run(self.database,"del",key)
            else:
                val=str(rand.randrange(1000))
                model[key]=val
                run(self.database,"put",key,val)
        for i in range(10):
            key=f"key-{i}"
            for cmd in ("scan","get"):
                if key in model:
                    run(self.database,cmd,key,stdout=model[key]+"\n")
                else:
                    run(self.database,cmd,key,status=3)

    def test_demo_recovery_trace(self):
        demo=json.loads(run("demo").stdout)
        self.assertEqual(demo["before"]["valid_bytes"], demo["after"]["valid_bytes"])
        self.assertEqual(demo["lookup"], {"atlas": "interview", "boreal": None, "cirrus": "assessment", "delta": None})
        self.assertEqual(demo["after"]["recovered_bytes"],16)
        self.assertTrue(demo["second_restart_clean"])

    def test_benchmark_output_has_measurements(self):
        bench=json.loads(run("bench",250).stdout)
        self.assertEqual((bench["rows"],bench["lookups"],bench["runs"]),(250,128,5))
        self.assertTrue(bench["indexed_ms"]>0 and bench["scan_ms"]>0 and bench["file_bytes"]>0)


if __name__=="__main__":
    unittest.main(verbosity=2)
