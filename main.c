typedef enum
{
  USB_CDC_RX_BUFFER_OK   = 0U,
  USB_CDC_RX_BUFFER_NO_DATA
} USB_CDC_RX_BUFFER_StatusTypeDef;

#define HL_RX_BUFFER_SIZE 256 // usable capacity = 255 bytes (do not change!)

uint8_t rxBuffer[HL_RX_BUFFER_SIZE]; // Receive buffer
volatile uint8_t rxBufferHeadPos = 0; // read position
volatile uint8_t rxBufferTailPos = 0; // write position
volatile uint16_t rxOverflowCount = 0;

uint8_t CDC_GetRxBufferBytesAvailable_FS(void)
{
	return (uint8_t)(rxBufferTailPos - rxBufferHeadPos);
}

// producer callback (write to tail)
static int8_t CDC_Receive_FS(uint8_t *Buf, uint32_t *Len)
{
	USBD_CDC_SetRxBuffer(&hUsbDeviceFS, Buf);
	uint8_t tail = rxBufferTailPos;
	for (uint32_t i = 0; i < *Len; i++)
	{
		uint8_t nextTail = tail + 1;
		if (nextTail == rxBufferHeadPos)
		{
			rxOverflowCount += (*Len - i);
			break;
		}
		rxBuffer[tail] = Buf[i];
		tail = nextTail;
	}
	rxBufferTailPos = tail;
	USBD_CDC_ReceivePacket(&hUsbDeviceFS);
	return USBD_OK;
}

// consumer (read from head)
uint8_t CDC_ReadRxBuffer_FS(uint8_t *Buf, uint16_t Len)
{
	if (CDC_GetRxBufferBytesAvailable_FS() < Len)
		return USB_CDC_RX_BUFFER_NO_DATA;
	
	uint8_t head = rxBufferHeadPos;
	for (uint16_t i = 0; i < Len; i++)
	{
		Buf[i] = rxBuffer[head++];
	}
	rxBufferHeadPos = head;
	return USB_CDC_RX_BUFFER_OK;
}

void Read_CDC_AsyncByteStream(void)
{
	uint8_t head = rxBufferHeadPos;
	uint8_t tail = rxBufferTailPos;
	uint8_t bytesAvailable = tail - head;
	uint8_t RxData = 0;
	
	if (bytesAvailable > 0)
	{
		uint16_t bytesToRead = bytesAvailable >= 8 ? 8 : bytesAvailable; // 8 byte max
		if (CDC_ReadRxBuffer_FS(rxData, bytesToRead) == USB_CDC_RX_BUFFER_OK)
		{
			if (msgTxIndex == 0)
				receiveValue = rxData[0]; // CMD

			for (int i = 0; i < bytesToRead; i++)
			{
				//bounds check
				if (msgTxIndex >= sizeof(UserRxBufferFS))
				{
						msgTxIndex = 0;
						receiveValue = 0;
						break;
				}
				UserRxBufferFS[msgTxIndex++] = rxData[i];
			}
			parse_receiveValue(); // call CDC_Transmit_FS() elsewhere
		}
	}
}
