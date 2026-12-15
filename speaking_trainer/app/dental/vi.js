// Vietnamese for the dental clinic course, in the format of ../vi.js. Words already in ../vi.js keep that meaning unless listed here.
// "anh/chị" stands for the polite "you" to a patient.

// One block per lesson, one line per text: 6 sentences; 4 exchanges (patient, you); from lesson 16 also the question, 3 hints and the sample answer.
export const BLOCKS = `
Chào buổi sáng, chào mừng anh/chị đến phòng khám của chúng tôi.
Anh/chị có lịch hẹn trước không?
Cho tôi xin tên của anh/chị được không?
Mời anh/chị ngồi.
Nha sĩ sẽ khám cho anh/chị ngay.
Anh/chị có muốn uống chút nước không?
Xin chào, đây có phải phòng khám nha khoa không?
Vâng, đúng rồi. Xin chào mừng!
Tôi có lịch hẹn lúc mười giờ.
Tốt quá. Anh/chị tên là gì?
Tôi tên là Anna.
Cảm ơn chị Anna. Mời chị ngồi.
Tôi phải đợi bao lâu?
Khoảng năm phút.
`;

// The situation of each role-play.
export const SETUPS = `
Một bệnh nhân nước ngoài bước vào phòng khám.
`.trim().split('\n');

export const PHRASES = {
  finalT: ['Mời anh/chị ngồi và chờ.', 'Lần hẹn tới của anh/chị lúc tám giờ.'],
  finalS: ['Nha sĩ làm sạch răng cho anh/chị.', 'Cô ấy kiểm tra nướu của anh/chị và ghi chú.'],
  finalK: ['Mời anh/chị quay lại vào tuần sau.', 'Hãy đặt lịch khám định kỳ và giữ đúng hẹn.'],
  thin: ['Cảm ơn anh/chị, tôi nghĩ vậy là xong.', 'Hãy chải cả hai mặt của răng.'],
  this: ['Đây là nha sĩ, còn kia là y tá.', 'Họ sẽ gặp anh/chị ở đó trong giây lát.'],
  sh: ['Vui lòng cho tôi xem thẻ bảo hiểm của anh/chị.', 'Cô ấy nên chải răng sau mỗi bữa ăn.'],
  ch: ['Mời anh/chị chọn một chiếc ghế và ngồi xuống.', 'Chúng tôi kiểm tra từng chiếc răng và từng chỗ trám.'],
  z: ['Mời anh/chị nhắm mắt và thư giãn.', 'Đây là những lý do khiến nó bị đau.'],
  ee: ['Hãy giữ răng của anh/chị sạch sẽ.', 'Chúng tôi sẽ gặp lại anh/chị sau ba tuần.'],
  ae: ['Anh/chị có thể trả bằng tiền mặt hay thẻ?', 'Cảm ơn, mời anh/chị quay lại sau bữa trưa.'],
  lr: ['Mời anh/chị súc miệng và nghỉ một lát.', 'Chỗ trám của anh/chị trông rất tốt.'],
  clusters: ['Hãy chải răng và dùng chỉ nha khoa mỗi tối.', 'Mão răng của anh/chị chắc và trông rất đẹp.'],
  ed: ['Chúng tôi đã làm sạch và kiểm tra răng của anh/chị.', 'Anh/chị đã đặt lịch và thanh toán hôm qua.'],
  stress: ['Lịch hẹn của anh/chị vào thứ Bảy.', 'Chúng tôi có giá đặc biệt cho cấy ghép implant.'],
  pb: ['Vui lòng thanh toán ở quầy lễ tân.', 'Ngày mai anh/chị sẽ đỡ đau hơn.'],
};

// Words of this course, as they are used here. Several forms of a word can share a line.
export const WORDS = `
anna: Anna (tên riêng)
appointment appointments: lịch hẹn
booked book booking: đặt lịch, đặt chỗ
brush brushing brushed: chải răng; bàn chải
check-up check-ups: khám định kỳ
cleans clean cleaning cleaned: làm sạch; sạch
clinic clinics: phòng khám
crown crowns: mão răng, răng sứ bọc
dental: nha khoa, thuộc về răng
dentist dentists: nha sĩ
filling fillings: chỗ trám răng, trám răng
floss flossing: dùng chỉ nha khoa; chỉ nha khoa
foreign: nước ngoài
gums gum: nướu, lợi
hurts hurt hurting: đau, làm đau
implants implant: trụ cấy ghép implant
insurance: bảo hiểm
meal meals: bữa ăn
nurse nurses: y tá
paid pay paying: trả tiền, thanh toán
pain: cơn đau, sự đau
patient patients: bệnh nhân
reasons reason: lý do
relax relaxed: thư giãn
rinse rinsing: súc miệng
special: đặc biệt
teeth: răng (số nhiều)
tooth: răng, chiếc răng
water: nước
`;
