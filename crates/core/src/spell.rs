use std::fs;
use std::path::Path;

/// Deterministic, offline spell checking helpers.
///
/// v1 foundation: dictionary-file presence/word-list lookup API. The actual
/// Hunspell engine (`spellbook`) is wired when dictionary assets are packaged.
/// This module provides the stable, non-AI, offline interface used by apps.
use crate::error::Result;

#[derive(Debug, Clone, Default)]
pub struct SpellChecker {
    words: std::collections::BTreeSet<String>,
}

impl SpellChecker {
    #[must_use]
    pub fn new() -> Self {
        Self::default()
    }

    pub fn load_word_list(&mut self, path: &Path) -> Result<usize> {
        let text = fs::read_to_string(path)?;
        let mut count = 0usize;
        for line in text.lines() {
            let w = line.trim();
            if w.is_empty() || w.starts_with('#') {
                continue;
            }
            self.words.insert(w.to_lowercase());
            count += 1;
        }
        Ok(count)
    }

    #[must_use]
    pub fn is_correct(&self, word: &str) -> bool {
        if word.is_empty() {
            return true;
        }
        if word.chars().all(|c| !c.is_alphabetic()) {
            return true;
        }
        self.words.contains(&word.to_lowercase())
    }

    #[must_use]
    pub fn suggestions(&self, word: &str, limit: usize) -> Vec<String> {
        // Deterministic, simple edit-distance-free prefix/containment suggestions.
        let needle = word.to_lowercase();
        let mut out: Vec<String> = self
            .words
            .iter()
            .filter(|w| {
                w.starts_with(&needle) || needle.starts_with(w.as_str()) || w.contains(&needle)
            })
            .take(limit)
            .cloned()
            .collect();
        out.sort();
        out.truncate(limit);
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn basic_lookup() {
        let mut s = SpellChecker::new();
        s.words.insert("hello".into());
        s.words.insert("world".into());
        assert!(s.is_correct("Hello"));
        assert!(!s.is_correct("helo"));
        assert_ne!(s.suggestions("hel", 5).len(), 0);
    }
}
