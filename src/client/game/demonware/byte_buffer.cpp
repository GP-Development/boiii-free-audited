#include <std_include.hpp>

#include "byte_buffer.hpp"
#include <utils/string.hpp>

namespace demonware {
bool byte_buffer::read_bool(bool *output) {
  return this->read_typed(1, 1, output);
}

bool byte_buffer::read_byte(char *output) {
  return this->read_typed(2, 1, output);
}

bool byte_buffer::read_ubyte(unsigned char *output) {
  return this->read_typed(3, 1, output);
}

bool byte_buffer::read_int16(short *output) {
  return this->read_typed(5, 2, output);
}

bool byte_buffer::read_uint16(unsigned short *output) {
  return this->read_typed(6, 2, output);
}

bool byte_buffer::read_int32(int *output) {
  return this->read_typed(7, 4, output);
}

bool byte_buffer::read_uint32(unsigned int *output) {
  return this->read_typed(8, 4, output);
}

bool byte_buffer::read_int64(__int64 *output) {
  return this->read_typed(9, 8, output);
}

bool byte_buffer::read_uint64(unsigned __int64 *output) {
  return this->read_typed(10, 8, output);
}

bool byte_buffer::read_float(float *output) {
  return this->read_typed(13, 4, output);
}

// The value is 0 if it can't be read, so that callers never use what happened
// to be in memory
bool byte_buffer::read_typed(const char type, const int bytes, void *output) {
  std::memset(output, 0, static_cast<size_t>(bytes));
  return this->read_data_type(type) && this->read(bytes, output);
}

std::optional<std::string_view> byte_buffer::read_text() {
  if (!this->read_data_type(16))
    return std::nullopt;

  const std::string_view rest =
      std::string_view(this->buffer_).substr(this->current_byte_);
  const size_t length = rest.find('\0');
  if (length == std::string_view::npos)
    return std::nullopt;

  this->current_byte_ += length + 1;
  return rest.substr(0, length);
}

bool byte_buffer::read_string(std::string *output) {
  output->clear();
  const std::optional<std::string_view> text = this->read_text();
  if (!text)
    return false;

  output->assign(*text);
  return true;
}

bool byte_buffer::read_string(char *output, const int length) {
  if (length <= 0)
    return false;

  output[0] = '\0';
  const std::optional<std::string_view> text = this->read_text();
  if (!text)
    return false;

  // The view ends in a terminator inside the buffer
  utils::string::copy(output, static_cast<size_t>(length), text->data());
  return true;
}

bool byte_buffer::read_blob(std::string *output) {
  output->clear();
  char *data;
  int length;
  if (!this->read_blob(&data, &length))
    return false;

  output->assign(data, static_cast<size_t>(length));
  return true;
}

bool byte_buffer::read_blob(char **output, int *length) {
  *output = nullptr;
  *length = 0;

  uint32_t size;
  if (!this->read_data_type(0x13) || !this->read_uint32(&size) ||
      size > this->buffer_.size() - this->current_byte_ || size > INT_MAX) {
    return false;
  }

  *output = this->buffer_.data() + this->current_byte_;
  *length = static_cast<int>(size);
  this->current_byte_ += size;

  return true;
}

bool byte_buffer::read_data_type(const char expected) {
  if (!this->use_data_types_)
    return true;

  char type;
  return this->read(1, &type) && type == expected;
}

bool byte_buffer::read_array_header(const unsigned char expected,
                                    unsigned int *element_count,
                                    unsigned int *element_size) {
  if (element_count)
    *element_count = 0;
  if (element_size)
    *element_size = 0;

  if (!this->read_data_type(expected + 100))
    return false;

  uint32_t array_size, el_count;
  if (!this->read_uint32(&array_size))
    return false;

  this->set_use_data_types(false);
  const bool has_count = this->read_uint32(&el_count);
  this->set_use_data_types(true);
  if (!has_count)
    return false;

  if (element_count)
    *element_count = el_count;
  if (element_size)
    *element_size = el_count ? array_size / el_count : 0;

  return true;
}

bool byte_buffer::write_bool(bool data) {
  this->write_data_type(1);
  return this->write(1, &data);
}

bool byte_buffer::write_byte(char data) {
  this->write_data_type(2);
  return this->write(1, &data);
}

bool byte_buffer::write_ubyte(unsigned char data) {
  this->write_data_type(3);
  return this->write(1, &data);
}

bool byte_buffer::write_int16(short data) {
  this->write_data_type(5);
  return this->write(2, &data);
}

bool byte_buffer::write_uint16(unsigned short data) {
  this->write_data_type(6);
  return this->write(2, &data);
}

bool byte_buffer::write_int32(int data) {
  this->write_data_type(7);
  return this->write(4, &data);
}

bool byte_buffer::write_uint32(unsigned int data) {
  this->write_data_type(8);
  return this->write(4, &data);
}

bool byte_buffer::write_int64(__int64 data) {
  this->write_data_type(9);
  return this->write(8, &data);
}

bool byte_buffer::write_uint64(unsigned __int64 data) {
  this->write_data_type(10);
  return this->write(8, &data);
}

bool byte_buffer::write_data_type(char data) {
  if (!this->use_data_types_)
    return true;
  return this->write(1, &data);
}

bool byte_buffer::write_float(float data) {
  this->write_data_type(13);
  return this->write(4, &data);
}

bool byte_buffer::write_string(const std::string &data) {
  return this->write_string(data.data());
}

bool byte_buffer::write_string(const char *data) {
  this->write_data_type(16);
  return this->write(static_cast<int>(strlen(data)) + 1, data);
}

bool byte_buffer::write_blob(const std::string &data) {
  return this->write_blob(data.data(), static_cast<INT>(data.size()));
}

bool byte_buffer::write_blob(const char *data, const int length) {
  this->write_data_type(0x13);
  this->write_uint32(length);

  return this->write(length, data);
}

bool byte_buffer::write_array_header(const unsigned char type,
                                     const unsigned int element_count,
                                     const unsigned int element_size) {
  const auto using_types = this->is_using_data_types();
  this->set_use_data_types(false);

  auto result = this->write_ubyte(type + 100);

  this->set_use_data_types(true);
  result &= this->write_uint32(element_count * element_size);
  this->set_use_data_types(false);

  result &= this->write_uint32(element_count);

  this->set_use_data_types(using_types);
  return result;
}

bool byte_buffer::read(const int bytes, void *output) {
  if (bytes < 0 ||
      static_cast<size_t>(bytes) > this->buffer_.size() - this->current_byte_)
    return false;

  std::memmove(output, this->buffer_.data() + this->current_byte_, bytes);
  this->current_byte_ += bytes;

  return true;
}

bool byte_buffer::write(const int bytes, const void *data) {
  this->buffer_.append(static_cast<const char *>(data), bytes);
  this->current_byte_ += bytes;
  return true;
}

bool byte_buffer::write(const std::string &data) {
  return this->write(static_cast<int>(data.size()), data.data());
}

void byte_buffer::set_use_data_types(const bool use_data_types) {
  this->use_data_types_ = use_data_types;
}

size_t byte_buffer::size() const { return this->buffer_.size(); }

bool byte_buffer::is_using_data_types() const { return use_data_types_; }

std::string &byte_buffer::get_buffer() { return this->buffer_; }

std::string byte_buffer::get_remaining() {
  return std::string(this->buffer_.begin() + this->current_byte_,
                     this->buffer_.end());
}

bool byte_buffer::has_more_data() const {
  return this->buffer_.size() > this->current_byte_;
}
} // namespace demonware
