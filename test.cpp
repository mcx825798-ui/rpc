#include <iostream>
#include <cstddef>
using namespace std;

//__attribute__
struct C1 {
 char a;
 int b;
 unsigned short c;
 long d;
 unsigned long long e;
 char f;
} __attribute__((aligned));

#pragma pack(16)
struct B4 {
 char a;
 int b;
 unsigned short c;
 long d;
 unsigned long long e;
 char f;
};
#pragma pack()

// 添加一个普通结构体作为对比
struct Normal {
 char a;
 int b;
 unsigned short c;
 long d;
 unsigned long long e;
 char f;
};

// 添加一个明确指定对齐值的结构体
struct C1_explicit {
 char a;
 int b;
 unsigned short c;
 long d;
 unsigned long long e;
 char f;
} __attribute__((aligned(16)));

// 1. 普通结构体（默认对齐）
struct NormalSimple {
    char a;
    int b;
    char c;
};

// 2. #pragma pack(1) - 紧密打包
#pragma pack(1)
struct Packed1 {
    char a;
    int b;
    char c;
};
#pragma pack()

// 3. #pragma pack(2) - 最大对齐2字节
#pragma pack(2)
struct Packed2 {
    char a;
    int b;
    char c;
};
#pragma pack()

// 4. #pragma pack(16) - 最大对齐16字节
#pragma pack(16)
struct Packed16 {
    char a;
    int b;
    char c;
};
#pragma pack()

// 5. __attribute__((aligned)) - 默认最大对齐
struct AlignedDefault {
    char a;
    int b;
    char c;
} __attribute__((aligned));

// 6. __attribute__((aligned(8))) - 指定8字节对齐
struct Aligned8 {
    char a;
    int b;
    char c;
} __attribute__((aligned(8)));

// 7. __attribute__((aligned(32))) - 指定32字节对齐
struct Aligned32 {
    char a;
    int b;
    char c;
} __attribute__((aligned(32)));

// 8. 组合使用：#pragma pack + __attribute__
#pragma pack(1)
struct PackedAndAligned {
    char a;
    int b;
    char c;
} __attribute__((aligned(16)));
#pragma pack()

int main() {
    cout << "=== 结构体大小对比 ===" << endl;
    cout << "Normal 结构体: " << sizeof(Normal) << " 字节" << endl;
    cout << "C1 (__attribute__((aligned))): " << sizeof(C1) << " 字节" << endl;
    cout << "C1_explicit (__attribute__((aligned(16)))): " << sizeof(C1_explicit) << " 字节" << endl;
    cout << "B4 (#pragma pack(16)): " << sizeof(B4) << " 字节" << endl;
    
    cout << "\n=== 结构体对齐要求 ===" << endl;
    cout << "alignof(Normal): " << alignof(Normal) << " 字节" << endl;
    cout << "alignof(C1): " << alignof(C1) << " 字节" << endl;
    cout << "alignof(C1_explicit): " << alignof(C1_explicit) << " 字节" << endl;
    cout << "alignof(B4): " << alignof(B4) << " 字节" << endl;
    
    cout << "\n=== 基础数据类型对齐要求 ===" << endl;
    cout << "alignof(char): " << alignof(char) << " 字节" << endl;
    cout << "alignof(int): " << alignof(int) << " 字节" << endl;
    cout << "alignof(unsigned short): " << alignof(unsigned short) << " 字节" << endl;
    cout << "alignof(long): " << alignof(long) << " 字节" << endl;
    cout << "alignof(unsigned long long): " << alignof(unsigned long long) << " 字节" << endl;
    
    cout << "\n=== 成员偏移量对比 ===" << endl;
    cout << "Normal结构体偏移量:" << endl;
    cout << "  a: " << offsetof(Normal, a) << ", b: " << offsetof(Normal, b) 
         << ", c: " << offsetof(Normal, c) << ", d: " << offsetof(Normal, d) 
         << ", e: " << offsetof(Normal, e) << ", f: " << offsetof(Normal, f) << endl;
         
    cout << "C1结构体偏移量:" << endl;
    cout << "  a: " << offsetof(C1, a) << ", b: " << offsetof(C1, b) 
         << ", c: " << offsetof(C1, c) << ", d: " << offsetof(C1, d) 
         << ", e: " << offsetof(C1, e) << ", f: " << offsetof(C1, f) << endl;
         
    cout << "B4结构体偏移量:" << endl;
    cout << "  a: " << offsetof(B4, a) << ", b: " << offsetof(B4, b) 
         << ", c: " << offsetof(B4, c) << ", d: " << offsetof(B4, d) 
         << ", e: " << offsetof(B4, e) << ", f: " << offsetof(B4, f) << endl;
    
    cout << "\n=== 详细分析 ===" << endl;
    cout << "成员总大小: char(1) + int(4) + short(2) + long(8) + longlong(8) + char(1) = 24字节" << endl;
    cout << "最后一个成员结束位置: 32 + 1 = 33字节" << endl;
    
    cout << "\n=== #pragma pack 和 __attribute__((aligned)) 详解 ===" << endl;
    
    cout << "\n1. 普通结构体（默认对齐）" << endl;
    cout << "sizeof(NormalSimple): " << sizeof(NormalSimple) << ", alignof: " << alignof(NormalSimple) << endl;
    cout << "偏移量 - a:" << offsetof(NormalSimple, a) << ", b:" << offsetof(NormalSimple, b) << ", c:" << offsetof(NormalSimple, c) << endl;
    
    cout << "\n2. #pragma pack(1) - 紧密打包，无填充" << endl;
    cout << "sizeof(Packed1): " << sizeof(Packed1) << ", alignof: " << alignof(Packed1) << endl;
    cout << "偏移量 - a:" << offsetof(Packed1, a) << ", b:" << offsetof(Packed1, b) << ", c:" << offsetof(Packed1, c) << endl;
    
    cout << "\n3. #pragma pack(2) - 最大对齐2字节" << endl;
    cout << "sizeof(Packed2): " << sizeof(Packed2) << ", alignof: " << alignof(Packed2) << endl;
    cout << "偏移量 - a:" << offsetof(Packed2, a) << ", b:" << offsetof(Packed2, b) << ", c:" << offsetof(Packed2, c) << endl;
    
    cout << "\n4. #pragma pack(16) - 最大对齐16字节" << endl;
    cout << "sizeof(Packed16): " << sizeof(Packed16) << ", alignof: " << alignof(Packed16) << endl;
    cout << "偏移量 - a:" << offsetof(Packed16, a) << ", b:" << offsetof(Packed16, b) << ", c:" << offsetof(Packed16, c) << endl;
    
    cout << "\n5. __attribute__((aligned)) - 默认最大对齐" << endl;
    cout << "sizeof(AlignedDefault): " << sizeof(AlignedDefault) << ", alignof: " << alignof(AlignedDefault) << endl;
    cout << "偏移量 - a:" << offsetof(AlignedDefault, a) << ", b:" << offsetof(AlignedDefault, b) << ", c:" << offsetof(AlignedDefault, c) << endl;
    
    cout << "\n6. __attribute__((aligned(8))) - 8字节对齐" << endl;
    cout << "sizeof(Aligned8): " << sizeof(Aligned8) << ", alignof: " << alignof(Aligned8) << endl;
    cout << "偏移量 - a:" << offsetof(Aligned8, a) << ", b:" << offsetof(Aligned8, b) << ", c:" << offsetof(Aligned8, c) << endl;
    
    cout << "\n7. __attribute__((aligned(32))) - 32字节对齐" << endl;
    cout << "sizeof(Aligned32): " << sizeof(Aligned32) << ", alignof: " << alignof(Aligned32) << endl;
    cout << "偏移量 - a:" << offsetof(Aligned32, a) << ", b:" << offsetof(Aligned32, b) << ", c:" << offsetof(Aligned32, c) << endl;
    
    cout << "\n8. 组合使用：#pragma pack(1) + __attribute__((aligned(16)))" << endl;
    cout << "sizeof(PackedAndAligned): " << sizeof(PackedAndAligned) << ", alignof: " << alignof(PackedAndAligned) << endl;
    cout << "偏移量 - a:" << offsetof(PackedAndAligned, a) << ", b:" << offsetof(PackedAndAligned, b) << ", c:" << offsetof(PackedAndAligned, c) << endl;
    
    cout << "\n=== 总结说明 ===" << endl;
    cout << "#pragma pack(N): 限制成员最大对齐为N字节，影响成员间的填充" << endl;
    cout << "__attribute__((aligned(N))): 强制整个结构体按N字节对齐，影响结构体尾部填充" << endl;
    cout << "两者可以组合使用，分别控制内部布局和外部对齐" << endl;
    
    return 0;
}