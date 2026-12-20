// SPDX-License-Identifier: LGPL-2.1-or-later
package domcore

/*
#cgo LDFLAGS: -L${SRCDIR} -lclients
#include <stdlib.h>
#include "bridge.h"
*/
import "C"
import (
    "runtime"
    "errors"
    "unsafe"
)

type handle struct { ptr *C.dc_box }
func own(p *C.dc_box) *handle {
    if p == nil { return nil }
    h := &handle{p}
    runtime.SetFinalizer(h, func(v *handle) { C.dc_dispose(v.ptr) })
    return h
}
func (h *handle) identity() uintptr {
    id := uintptr(C.dc_identity(h.ptr))
    runtime.KeepAlive(h)
    return id
}
func invoke(id int, receiver *handle, args ...any) (C.dc_value, error) {
    var vals [4]C.dc_arg
    var self *C.dc_box
    if receiver != nil {self=receiver.ptr} else if id!=0 {return C.dc_value{}, errors.New("nil receiver")}
    for i,v:=range args {
        switch a:=v.(type) {
        case string:
            vals[i].text=C.CString(a)
            vals[i].length=C.size_t(len(a))
            defer C.free(unsafe.Pointer(vals[i].text))
        case float64: vals[i].number=C.double(a)
        case bool: if a {vals[i].number=1}
        case *handle: if a!=nil {vals[i].object=a.ptr}
        }
    }
    result:=C.dc_call(C.int(id),self,&vals[0])
    runtime.KeepAlive(receiver)
    runtime.KeepAlive(args)
    if result.failed!=0 {return C.dc_value{},errors.New(take(result))}
    return result,nil
}
func take(v C.dc_value) string {
    defer C.dc_free_text(v.text)
    return C.GoStringN(v.text,C.int(v.length))
}
