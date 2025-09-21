# SPI Master Demo trên STM32F103 (Keil C, SPL)

## Giới thiệu
Chương trình minh họa việc cấu hình **SPI1** (Master) và giao tiếp song song với việc gửi dữ liệu qua **UART1**.  
Khi chạy, STM32F103 sẽ gửi dữ liệu SPI, nhận lại giá trị từ Slave, và in kết quả ra UART (9600 baud).  

## Chức năng chính
- **UART1 (PA9 - TX, PA10 - RX)**  
  - Baudrate: 9600, 8N1 (8 data bits, 1 stop bit, no parity).  
  - Dùng để debug/hiển thị dữ liệu gửi và nhận từ SPI.  

- **SPI1 (Master mode)**  
  - Pinout:  
    - PA5: SCK  
    - PA6: MISO  
    - PA7: MOSI  
    - PA4: CS (Chip Select, điều khiển bằng phần mềm)  
  - Mode: CPOL = 0, CPHA = 0 (SPI Mode 0).  
  - BaudRatePrescaler: PCLK2/16.  

- **Chương trình chính**  
  - Gửi lệnh `0x9F` để đọc thông tin từ Slave.  
  - In giá trị TX/RX ra UART.  
  - Trong vòng lặp, liên tục gửi `0x55` và nhận lại dữ liệu phản hồi từ Slave.  

## Yêu cầu phần cứng
- STM32F103C8T6 (hoặc dòng STM32F1 tương đương).  
- Module SPI Slave (ví dụ: cảm biến, flash SPI hoặc thiết bị giả lập).  
- USB-TTL để quan sát UART (9600 baud).  


