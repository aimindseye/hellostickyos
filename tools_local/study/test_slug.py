#!/usr/bin/env python3
"""Keep offline deck directory names compatible with existing review data."""

import unittest

from study import slug


class DeckSlugTests(unittest.TestCase):
    def test_existing_directory_names(self):
        cases = {
            "Default": "default",
            "Mandarin: Vocabulary": "mandarin-vocabulary",
            "Japanese::Core 2000::Step 01": "japanese-core-2000-step-01",
            "Spanish::Food & Drink": "spanish-food-drink",
            "AnkiDroid Japanese Core 2000 Step 01 Vocab and Sentences":
                "ankidroid-japanese-core-2000-st-e94fada5",
            "日本語": "deck-c12140a0",
            "日本語::漢字": "deck-624d9916",
            "Русский": "deck-5537fc8e",
            "Ελληνικά": "deck-08a6101b",
            "Travel::Food": "travel-food",
            "Spanish::Food": "spanish-food",
        }
        for name, expected in cases.items():
            with self.subTest(name=name):
                self.assertEqual(slug(name), expected)
                self.assertLessEqual(len(expected), 47)
        self.assertEqual(len(set(cases.values())), len(cases))


if __name__ == "__main__":
    unittest.main()
