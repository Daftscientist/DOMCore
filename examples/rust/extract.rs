use domcore::Window;

fn main() -> Result<(), String> {
    let html = std::io::read_to_string(std::io::stdin()).map_err(|e| e.to_string())?;
    let window = Window::new(&html)?;
    let links = window.document()?.evaluate("//article/a[@href]")?;
    for i in 0..links.snapshot_length()? {
        let node = links.snapshot_item(i)?.ok_or("Missing link")?;
        let link = node.as_element()?.ok_or("Expected an element")?;
        println!("{}\t{}", link.text_content()?, link.get_attribute("href")?);
    }
    Ok(())
}
