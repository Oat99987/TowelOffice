use toweloffice_core::command::{Command, CommandContext, CommandStack};
use toweloffice_core::error::Result;

#[derive(Debug, Default)]
struct Doc {
    text: String,
}
impl CommandContext for Doc {
    fn as_any_mut(&mut self) -> &mut dyn std::any::Any {
        self
    }
}

#[derive(Debug)]
struct Insert {
    pos: usize,
    s: String,
}
impl Command for Insert {
    fn name(&self) -> &str {
        "insert"
    }
    fn apply(&mut self, ctx: &mut dyn CommandContext) -> Result<()> {
        let d = ctx.as_any_mut().downcast_mut::<Doc>().unwrap();
        d.text.insert_str(self.pos.min(d.text.len()), &self.s);
        Ok(())
    }
    fn revert(&mut self, ctx: &mut dyn CommandContext) -> Result<()> {
        let d = ctx.as_any_mut().downcast_mut::<Doc>().unwrap();
        let end = (self.pos + self.s.len()).min(d.text.len());
        d.text.replace_range(self.pos.min(end)..end, "");
        Ok(())
    }
}

#[test]
fn command_stack_tracks_dirty() {
    let mut stack = CommandStack::new();
    let mut doc = Doc::default();
    stack
        .execute(
            Box::new(Insert {
                pos: 0,
                s: "hi".into(),
            }),
            &mut doc,
        )
        .unwrap();
    assert!(stack.is_dirty());
    stack.mark_saved();
    assert!(!stack.is_dirty());
    stack.undo(&mut doc).unwrap();
    assert!(stack.is_dirty());
    stack.redo(&mut doc).unwrap();
    assert!(!stack.is_dirty());
}
