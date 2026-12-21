// Round-trip checks against the two libraries. Build:
//   clang++ -std=gnu++17 -Dgoogle=wireless_diagnostics::google -I<protobuf>/src \
//       protobuf_roundtrip.cc -lprotobuf-lite -lprotobuf   (exit status 0 means pass)
#include <google/protobuf/io/coded_stream.h>
#include <google/protobuf/io/zero_copy_stream_impl.h>
#include <google/protobuf/io/zero_copy_stream_impl_lite.h>
#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/text_format.h>
#include <cstdio>
#include <string>

#define CHECK_TRUE(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main() {
  using namespace google::protobuf;
  std::string buf;
  {
    io::StringOutputStream sos(&buf);
    io::CodedOutputStream out(&sos);
    out.WriteVarint32(300);
    out.WriteVarint64(0x123456789abcdefULL);
    out.WriteLittleEndian32(0xdeadbeef);
  }
  io::ArrayInputStream ais(buf.data(), (int)buf.size());
  io::CodedInputStream in(&ais);
  uint32 a; uint64 b; uint32 c;
  CHECK_TRUE(in.ReadVarint32(&a) && a == 300);
  CHECK_TRUE(in.ReadVarint64(&b) && b == 0x123456789abcdefULL);
  CHECK_TRUE(in.ReadLittleEndian32(&c) && c == 0xdeadbeef);

  FileDescriptorProto fd;
  fd.set_name("t.proto");
  fd.add_message_type()->set_name("M");
  std::string wire = fd.SerializeAsString();
  FileDescriptorProto back;
  CHECK_TRUE(back.ParseFromString(wire));
  CHECK_TRUE(back.message_type(0).name() == "M");

  std::string text;
  CHECK_TRUE(TextFormat::PrintToString(back, &text));
  FileDescriptorProto parsed;
  CHECK_TRUE(TextFormat::ParseFromString(text, &parsed));
  CHECK_TRUE(parsed.name() == "t.proto");

  DescriptorPool pool;
  const FileDescriptor* f = pool.BuildFile(back);
  CHECK_TRUE(f != NULL && f->FindMessageTypeByName("M") != NULL);
  std::puts("protobuf roundtrip ok");
  return 0;
}
