.intel_syntax noprefix
.text
# u64 host_call(Ctx* c, void* target): run a Windows function with guest registers and stack arguments
.globl host_call
.def host_call; .scl 2; .type 32; .endef
.seh_proc host_call
host_call:
  push rbx
  .seh_pushreg rbx
  sub rsp, 0xa0
  .seh_stackalloc 0xa0
  .seh_endprologue
  mov rbx, rcx
  mov rax, rdx
  mov r10, [rbx+0x20]
  add r10, 8
  .irp o, 0x20,0x30,0x40,0x50,0x60,0x70,0x80,0x90
  movups xmm4, [r10+\o]
  movups [rsp+\o], xmm4
  .endr
  movaps xmm0, [rbx+0x80]
  movaps xmm1, [rbx+0x90]
  movaps xmm2, [rbx+0xa0]
  movaps xmm3, [rbx+0xb0]
  mov rcx, [rbx+8]
  mov rdx, [rbx+16]
  mov r8, [rbx+64]
  mov r9, [rbx+72]
  call rax
  mov [rbx], rax
  movaps [rbx+0x80], xmm0
  add rsp, 0xa0
  pop rbx
  ret
.seh_endproc

# Windows tried to execute a guest address (now in r11): forward to the recompiled function
.globl cb_entry
.def cb_entry; .scl 2; .type 32; .endef
.seh_proc cb_entry
cb_entry:
  sub rsp, 0x68
  .seh_stackalloc 0x68
  .seh_endprologue
  mov [rsp+0x70], rcx
  mov [rsp+0x78], rdx
  mov [rsp+0x80], r8
  mov [rsp+0x88], r9
  movaps [rsp+0x20], xmm0
  movaps [rsp+0x30], xmm1
  movaps [rsp+0x40], xmm2
  movaps [rsp+0x50], xmm3
  mov rcx, r11
  lea rdx, [rsp+0x70]
  lea r8, [rsp+0x20]
  call cb_dispatch
  movaps xmm0, [rsp+0x20]
  add rsp, 0x68
  ret
.seh_endproc
