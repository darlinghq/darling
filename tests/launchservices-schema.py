#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""Exercise the bundled LaunchServices schema with two SQLite connections."""

from contextlib import closing
from pathlib import Path
import sqlite3
import tempfile
import unittest


SCHEMA_PATH = (
    Path(__file__).resolve().parents[1]
    / "src/frameworks/CoreServices/src/LaunchServices/launchservicesd/schema.sql"
)
SCHEMA = SCHEMA_PATH.read_text()


class SchemaTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "registry.sqlite"

    def test_interrupted_setup_keeps_all_schema_changes_private(self):
        def stop_at_uti(action, table, column, database, trigger):
            if action == sqlite3.SQLITE_CREATE_TABLE and table == "uti":
                return sqlite3.SQLITE_DENY
            return sqlite3.SQLITE_OK

        with closing(sqlite3.connect(self.path)) as writer:
            writer.set_authorizer(stop_at_uti)
            with self.assertRaises(sqlite3.DatabaseError):
                writer.executescript(SCHEMA)
            with closing(sqlite3.connect(self.path)) as reader:
                self.assertEqual(reader.execute("SELECT name FROM sqlite_master").fetchall(), [])
            writer.rollback()
            writer.set_authorizer(None)
            writer.executescript(SCHEMA)

        with closing(sqlite3.connect(self.path)) as reader:
            version = reader.execute("SELECT value FROM globals WHERE key='version'").fetchone()
            self.assertEqual(version, ("3",))
            self.assertEqual(reader.execute("SELECT count(*) FROM uti").fetchone(), (0,))

    def test_repair_keeps_existing_registry_data(self):
        with closing(sqlite3.connect(self.path)) as registry:
            registry.executescript("""
                CREATE TABLE globals (key TEXT PRIMARY KEY, value TEXT);
                CREATE TABLE bundle (
                    id INTEGER PRIMARY KEY AUTOINCREMENT, path TEXT NOT NULL,
                    bundle_id TEXT NOT NULL, checksum INTEGER NOT NULL,
                    package_type TEXT, creator TEXT, signature TEXT
                );
                INSERT INTO globals VALUES ('version', '4'), ('knowledge_uuid', X'99');
                INSERT INTO bundle (id,path,bundle_id,checksum)
                    VALUES (17, '/Applications/Test.app', 'org.darling.probe.existing-record', 81);
            """)
            registry.executescript(SCHEMA)
            registry.executescript(SCHEMA)
            self.assertEqual(registry.execute("SELECT count(*) FROM uti").fetchone(), (0,))
            self.assertEqual(registry.execute("SELECT count(*) FROM bundle_url_type_scheme").fetchone(), (0,))
            self.assertEqual(registry.execute("SELECT id,checksum FROM bundle").fetchall(), [(17, 81)])
            self.assertEqual(registry.execute("SELECT value FROM globals WHERE key='version'").fetchone(), ("4",))
            self.assertEqual(registry.execute("SELECT hex(value) FROM globals WHERE key='knowledge_uuid'").fetchone(), ("99",))


if __name__ == "__main__":
    unittest.main()
