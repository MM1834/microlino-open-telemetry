import os
from pathlib import Path
import stat
import tempfile
import unittest

from tools.mqtt.bootstrap_cognito_refresh import replace_env_value


class BootstrapRefreshTests(unittest.TestCase):
    def test_replaces_secret_without_changing_permissions_or_duplicates(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "bridge.env"
            path.write_text("A=1\nMOT_COGNITO_REFRESH_TOKEN=old\n", encoding="utf-8")
            path.chmod(0o640)
            replace_env_value(path, "MOT_COGNITO_REFRESH_TOKEN", "new-secret")
            self.assertEqual(
                "A=1\nMOT_COGNITO_REFRESH_TOKEN=new-secret\n",
                path.read_text(encoding="utf-8"),
            )
            self.assertEqual(0o640, stat.S_IMODE(path.stat().st_mode))

    def test_rejects_symlink_target(self):
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / "target"
            target.write_text("A=1\n", encoding="utf-8")
            link = Path(directory) / "link"
            os.symlink(target, link)
            with self.assertRaises(RuntimeError):
                replace_env_value(link, "TOKEN", "secret")


if __name__ == "__main__":
    unittest.main()
