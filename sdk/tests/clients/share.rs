fn main() -> Result<(), String> {
    let w = domcore::Window::new("<main style='width:64px'></main>")?;
    let doc = w.document()?;
    assert!(doc.query_selector("aside")?.is_none());
    assert!(doc.query_selector("[").is_err());
    let item = doc.query_selector("main")?.unwrap();
    let jobs: Vec<_> = (0..6).map(|i| {
        let element = item.clone();
        let doc = doc.clone();
        std::thread::spawn(move || {
            assert_eq!(doc.query_selector("main").unwrap().unwrap(), element);
            let key = format!("data-w{i}");
            for n in 0..20 {
                element.set_attribute(&key,&n.to_string()).unwrap();
                assert_eq!(element.get_attribute(&key).unwrap(), n.to_string());
                assert_eq!(element.get_bounding_client_rect().unwrap().width().unwrap(),64.);
            }
        })
    }).collect();
    drop(w);
    drop(doc);
    for job in jobs {job.join().unwrap();}
    item.set_text_content("Hello")?;
    println!("{} {} {}",item.text_content()?,item.get_attribute("data-w5")?,item.get_bounding_client_rect()?.width()?);
    Ok(())
}
