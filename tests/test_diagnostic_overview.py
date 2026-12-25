"""Source regressions only; deliberately no firmware build."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]

class DiagnosticOverviewTests(unittest.TestCase):
    def test_all_status_cards_exist(self):
        source = (ROOT / 'src/app/diagnostics/DiagnosticsApi.cpp').read_text(encoding='utf-8')
        checks = set(re.findall(r'add\("([a-z_]+)"', source))
        required = {'wifi', 'ethernet', 'parser', 'serial', 'ir_output', 'modbus',
                    'time', 'meter', 'values', 'phases', 'history', 'memory',
                    'cpu', 'eco_led', 'mqtt', 'wifi_eco'}
        self.assertTrue(required.issubset(checks), required - checks)
        self.assertIn('shouldFeedSmlParser()', source)
        self.assertIn('shouldFeedD0Parser()', source)

    def test_first_view_not_dependent_on_javascript(self):
        page = (ROOT / 'src/app/web/MaintenanceWeb.cpp').read_text(encoding='utf-8')
        self.assertIn('body += diagnosticOverviewHtml();', page)
        self.assertIn('htmlEscape(check["detail"]', page)
        self.assertIn('htmlEscape(supportReportText(true))', page)
        self.assertIn("data-loaded='true'", page)
        self.assertIn("style='display:block;width:100%;min-height:360px", page)

    def test_browser_keeps_old_checks_on_error(self):
        script = (ROOT / 'web/diagnostics.js').read_text(encoding='utf-8')
        self.assertIn('out.replaceChildren(...cards)', script)
        self.assertIn('detail.textContent=check.detail', script)
        self.assertNotIn('out.innerHTML=j.tests.map', script)
        self.assertIn('Vorherige Statuswerte bleiben sichtbar', script)
