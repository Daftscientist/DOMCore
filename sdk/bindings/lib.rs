// SPDX-License-Identifier: LGPL-2.1-or-later
use std::{ffi::c_void, sync::Arc, ptr};
#[repr(C)]
struct Arg { object: *mut c_void, text: *const u8, len: usize, number: f64 }
impl Arg {
    fn num(number:f64) -> Self { Self {object:ptr::null_mut(),text:ptr::null(),len:0,number} }
    fn string(v:&str) -> Self { Self {text:v.as_ptr(),len:v.len(),..Self::num(0.)} }
    fn handle(h:&Handle) -> Self { Self {object:h.0,..Self::num(0.)} }
}
#[repr(C)]
struct Value { object:*mut c_void, text:*mut u8, len:usize, number:f64, failed:i32 }
extern "C" {
    fn dc_call(id:i32, receiver:*mut c_void, args:*const Arg)->Value;
    fn dc_dispose(p:*mut c_void);
    fn dc_identity(p:*mut c_void)->usize;
    fn dc_free_text(p:*mut u8);
}
#[derive(Debug)]
struct Handle(*mut c_void);
// The bridge boxes are immutable and each engine call dispatches synchronously.
// Arc keeps each borrowed argument alive through the call, including on errors.
unsafe impl Send for Handle {}
unsafe impl Sync for Handle {}
impl Drop for Handle { fn drop(&mut self){ unsafe {dc_dispose(self.0)} } }
impl PartialEq for Handle { fn eq(&self, other:&Self)->bool {
    unsafe {dc_identity(self.0)==dc_identity(other.0)}
}}
impl Value {
    fn string(self)->String { unsafe {
        let s=String::from_utf8_lossy(std::slice::from_raw_parts(self.text,self.len)).into_owned();
        dc_free_text(self.text);
        s
    }}
    fn handle(self)->Result<Arc<Handle>,String> {
        if self.object.is_null() {Err("No matching object".into())}
        else {Ok(Arc::new(Handle(self.object)))}
    }
}
fn invoke(id:i32, receiver:*mut c_void, args:&[Arg])->Result<Value,String>{
    let result=unsafe{dc_call(id,receiver,args.as_ptr())};
    if result.failed!=0 {Err(result.string())} else {Ok(result)}
}
