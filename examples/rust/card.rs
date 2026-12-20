use domcore::Window;

fn main() -> Result<(), String> {
    let window = Window::new("<!doctype html><style>body{margin:0}article{width:50%}</style><article>Hello</article>")?;
    let card = window.document()?.query_selector("article")?.ok_or("Missing article")?;
    let before = card.get_bounding_client_rect()?.width()?;
    card.set_text_content("Hello Leo")?;
    card.style()?.set_property("width", "320px")?;
    let after = window.get_computed_style(&card)?.get_property_value("width")?;
    println!("{before}px -> {after}");
    Ok(())
}
