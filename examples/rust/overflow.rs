use domcore::Window;

fn main() -> Result<(), String> {
    let html = std::io::read_to_string(std::io::stdin()).map_err(|e| e.to_string())?;
    let window = Window::new(&html)?;
    let articles = window.document()?.query_selector_all("article")?;
    for width in [375, 768, 1280] {
        window.resize_to(width, 720)?;
        for i in 0..articles.length()? {
            let node = articles.item(i)?.ok_or("Missing article")?;
            let article = node.as_element()?.ok_or("Expected an element")?;
            let rect = article.get_bounding_client_rect()?;
            if rect.left()? < 0.0 || rect.right()? > f64::from(width) {
                println!("{width}px: #{} overflows", article.id()?);
            }
        }
    }
    Ok(())
}
