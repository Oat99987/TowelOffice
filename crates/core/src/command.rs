use crate::error::{CoreError, Result};

/// A reversible command. Implementations must not perform I/O; they mutate the
/// in-memory document model only.
pub trait Command: std::fmt::Debug {
    fn name(&self) -> &str;
    fn apply(&mut self, ctx: &mut dyn CommandContext) -> Result<()>;
    fn revert(&mut self, ctx: &mut dyn CommandContext) -> Result<()>;

    /// Try to merge `next` into `self` (e.g. consecutive typing). Return true if merged.
    fn merge_with(&mut self, _next: &mut dyn Command) -> bool {
        false
    }
}

/// Context passed to commands. The concrete document model implements this.
pub trait CommandContext {
    fn as_any_mut(&mut self) -> &mut dyn std::any::Any;
}

#[derive(Debug, Default)]
pub struct CommandStack {
    undo: Vec<Box<dyn Command>>,
    redo: Vec<Box<dyn Command>>,
    dirty: bool,
    save_point: usize,
}

impl CommandStack {
    #[must_use]
    pub fn new() -> Self {
        Self::default()
    }

    pub fn execute(
        &mut self,
        mut cmd: Box<dyn Command>,
        ctx: &mut dyn CommandContext,
    ) -> Result<()> {
        cmd.apply(ctx)?;
        // Try merge with last undo command.
        let merged = match self.undo.last_mut() {
            Some(last) => last.merge_with(cmd.as_mut()),
            None => false,
        };
        if !merged {
            self.undo.push(cmd);
        }
        self.redo.clear();
        self.dirty = self.undo.len() != self.save_point;
        Ok(())
    }

    pub fn undo(&mut self, ctx: &mut dyn CommandContext) -> Result<()> {
        let mut cmd = self
            .undo
            .pop()
            .ok_or_else(|| CoreError::Command("nothing to undo".to_string()))?;
        cmd.revert(ctx)?;
        self.redo.push(cmd);
        self.dirty = self.undo.len() != self.save_point;
        Ok(())
    }

    pub fn redo(&mut self, ctx: &mut dyn CommandContext) -> Result<()> {
        let mut cmd = self
            .redo
            .pop()
            .ok_or_else(|| CoreError::Command("nothing to redo".to_string()))?;
        cmd.apply(ctx)?;
        self.undo.push(cmd);
        self.dirty = self.undo.len() != self.save_point;
        Ok(())
    }

    #[must_use]
    pub fn can_undo(&self) -> bool {
        !self.undo.is_empty()
    }

    #[must_use]
    pub fn can_redo(&self) -> bool {
        !self.redo.is_empty()
    }

    #[must_use]
    pub fn is_dirty(&self) -> bool {
        self.dirty
    }

    pub fn mark_saved(&mut self) {
        self.save_point = self.undo.len();
        self.dirty = false;
    }

    pub fn clear(&mut self) {
        self.undo.clear();
        self.redo.clear();
        self.save_point = 0;
        self.dirty = false;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[derive(Debug, Default)]
    struct Num(i32);
    impl CommandContext for Num {
        fn as_any_mut(&mut self) -> &mut dyn std::any::Any {
            self
        }
    }

    #[derive(Debug)]
    struct Add(i32, bool);
    impl Command for Add {
        fn name(&self) -> &'static str {
            "add"
        }
        fn apply(&mut self, ctx: &mut dyn CommandContext) -> Result<()> {
            let n = ctx.as_any_mut().downcast_mut::<Num>().unwrap();
            n.0 += self.0;
            self.1 = true;
            Ok(())
        }
        fn revert(&mut self, ctx: &mut dyn CommandContext) -> Result<()> {
            let n = ctx.as_any_mut().downcast_mut::<Num>().unwrap();
            n.0 -= self.0;
            Ok(())
        }
    }

    #[test]
    fn undo_redo() {
        let mut stack = CommandStack::new();
        let mut ctx = Num(0);
        stack.execute(Box::new(Add(2, false)), &mut ctx).unwrap();
        stack.execute(Box::new(Add(3, false)), &mut ctx).unwrap();
        assert_eq!(ctx.0, 5);
        assert!(stack.is_dirty());
        stack.undo(&mut ctx).unwrap();
        assert_eq!(ctx.0, 2);
        stack.redo(&mut ctx).unwrap();
        assert_eq!(ctx.0, 5);
        stack.mark_saved();
        assert!(!stack.is_dirty());
    }
}
