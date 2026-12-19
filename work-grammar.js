// Grammar for the work course: one pattern per lesson, in lesson order (index = id - 1), practised by swapping words.
// The patterns follow the level of each lesson: basic for level 1, explaining and discussing for level 2, arguing and persuading for level 3.
// Full forms (I am, do not) so the sentence checked is the one shown.
import { g } from './grammar.js';

export const WORK_GRAMMAR = [
  // 1, level 1
  g('I work in / on / with / as', 'in + nhóm hoặc phòng ban, on + sản phẩm hoặc dự án, with + thứ mình làm việc cùng, as + chức danh.', 'I work ___.',
    ['in the firmware team', 'Tôi làm trong nhóm firmware.'], ['on the brake controller', 'Tôi làm về bộ điều khiển phanh.'], ['with sensors and motors', 'Tôi làm việc với cảm biến và động cơ.'], ['from home on Fridays', 'Tôi làm ở nhà vào các ngày thứ Sáu.'], ['as a test engineer', 'Tôi làm kỹ sư kiểm thử.']),
  // 2, level 1
  g('am + -ing: what I am doing now', 'Nói việc đang làm trong mấy ngày này: I am + động từ thêm -ing. Rất hay dùng trong buổi họp đứng hằng ngày.', 'Right now I am working on ___.',
    ['the CAN driver', 'Hiện tôi đang làm driver CAN.'], ['the reset problem', 'Hiện tôi đang xử lý lỗi khởi động lại.'], ['the unit tests', 'Hiện tôi đang làm các bài kiểm thử đơn vị.'], ['the new bootloader', 'Hiện tôi đang làm bootloader mới.'], ['the review comments', 'Hiện tôi đang xử lý các góp ý review.']),
  // 3, level 1
  g('Could you help me …?', 'Nhờ giúp một cách lịch sự: Could you help me + động từ nguyên mẫu, hoặc help me with + danh từ.', 'Could you help me ___?',
    ['with this error', 'Bạn giúp tôi xử lý lỗi này được không?'], ['set up the board', 'Bạn giúp tôi cài đặt bo mạch được không?'], ['find the log file', 'Bạn giúp tôi tìm tệp log được không?'], ['understand this function', 'Bạn giúp tôi hiểu hàm này được không?'], ['connect the debugger', 'Bạn giúp tôi kết nối bộ gỡ lỗi được không?']),
  // 4, level 2
  g('It happens when …', 'Mô tả khi nào lỗi xảy ra: It happens when + câu ở hiện tại đơn (với it, he, she thì động từ thêm s).', 'It happens when ___.',
    ['the car wakes up', 'Lỗi xảy ra khi xe thức dậy.'], ['the voltage drops', 'Lỗi xảy ra khi điện áp bị sụt.'], ['two tasks run at once', 'Lỗi xảy ra khi hai tác vụ chạy cùng lúc.'], ['the buffer is full', 'Lỗi xảy ra khi bộ đệm bị đầy.'], ['we restart too quickly', 'Lỗi xảy ra khi chúng ta khởi động lại quá nhanh.']),
  // 5, level 2
  g('Could you explain why …?', 'Hỏi lý do một cách lịch sự trong code review: Could you explain why + một câu bình thường (không đảo ngữ).', 'Could you explain why ___?',
    ['you changed this line', 'Bạn giải thích giúp vì sao bạn sửa dòng này?'], ['you used a global variable', 'Bạn giải thích giúp vì sao bạn dùng biến toàn cục?'], ['this check is here', 'Bạn giải thích giúp vì sao có phép kiểm tra này ở đây?'], ['the loop starts at one', 'Bạn giải thích giúp vì sao vòng lặp bắt đầu từ một?'], ['we need this flag', 'Bạn giải thích giúp vì sao chúng ta cần cờ này?']),
  // 6, level 1
  g('Can you …?', 'Hỏi hoặc nhờ trong cuộc họp online: Can you + động từ nguyên mẫu? Lịch sự hơn thì dùng Could you.', 'Can you ___?',
    ['hear me', 'Bạn có nghe thấy tôi không?'], ['see my screen', 'Bạn có thấy màn hình của tôi không?'], ['share the slides', 'Bạn chia sẻ slide được không?'], ['turn on your camera', 'Bạn bật camera được không?'], ['mute your microphone', 'Bạn tắt micro được không?']),
  // 7, level 1
  g('There are + plural', 'Nói có cái gì ở đâu: There are + nhiều thứ (thêm s). Một thứ thì dùng There is: There is one switch.', 'There are ___ on the board.',
    ['two connectors', 'Trên bo mạch có hai đầu nối.'], ['four LEDs', 'Trên bo mạch có bốn đèn LED.'], ['three test points', 'Trên bo mạch có ba điểm đo.'], ['a lot of capacitors', 'Trên bo mạch có rất nhiều tụ điện.'], ['two small buttons', 'Trên bo mạch có hai nút bấm nhỏ.']),
  // 8, level 2
  g('It will take about …', 'Ước lượng thời gian: It will take about + khoảng thời gian. about = khoảng, chừng.', 'It will take about ___.',
    ['four hours', 'Việc này sẽ mất khoảng bốn tiếng.'], ['two days', 'Việc này sẽ mất khoảng hai ngày.'], ['a week', 'Việc này sẽ mất khoảng một tuần.'], ['half a day', 'Việc này sẽ mất khoảng nửa ngày.'], ['three sprints', 'Việc này sẽ mất khoảng ba sprint.']),
  // 9, level 2
  g('was + past participle (passive)', 'Bị động ở quá khứ: was + dạng thứ ba của động từ (run, repeated, done). Dùng khi việc quan trọng hơn người làm.', 'The test was ___.',
    ['run last night', 'Bài kiểm thử đã được chạy tối qua.'], ['run on the real board', 'Bài kiểm thử đã được chạy trên bo mạch thật.'], ['repeated three times', 'Bài kiểm thử đã được lặp lại ba lần.'], ['stopped after an hour', 'Bài kiểm thử đã bị dừng sau một tiếng.'], ['done at minus forty degrees', 'Bài kiểm thử đã được làm ở âm bốn mươi độ.']),
  // 10, level 1
  g('What do you mean by …?', 'Hỏi lại nghĩa của một từ hay một ý: What do you mean by + từ hoặc cụm từ?', 'What do you mean by ___?',
    ['urgent', 'Ý bạn là gì khi nói gấp?'], ['stable', 'Ý bạn là gì khi nói ổn định?'], ['a quick fix', 'Ý bạn là gì khi nói sửa nhanh?'], ['the next step', 'Ý bạn là gì khi nói bước tiếp theo?'], ['the old version', 'Ý bạn là gì khi nói phiên bản cũ?']),
  // 11, level 2
  g('must, must not', 'Viết và nói yêu cầu: must + động từ nguyên mẫu = bắt buộc; must not = cấm.', 'The system must ___.',
    ['wake up on CAN', 'Hệ thống phải thức dậy khi có tín hiệu CAN.'], ['start within one second', 'Hệ thống phải khởi động trong vòng một giây.'], ['store the last error', 'Hệ thống phải lưu lại lỗi gần nhất.'], ['work at low voltage', 'Hệ thống phải hoạt động được ở điện áp thấp.'], ['not reset while driving', 'Hệ thống không được khởi động lại khi xe đang chạy.']),
  // 12, level 2
  g('might be', 'Đoán nguyên nhân khi chưa chắc: It might be + danh từ = có thể là.', 'It might be ___.',
    ['a race condition', 'Có thể là lỗi tranh chấp dữ liệu.'], ['a timing problem', 'Có thể là vấn đề về thời gian.'], ['a stack overflow', 'Có thể là tràn ngăn xếp.'], ['a loose cable', 'Có thể là một sợi cáp bị lỏng.'], ['the wrong clock setting', 'Có thể là cài đặt xung nhịp bị sai.']),
  // 13, level 1
  g('Past simple: fixed, found, wrote', 'Kể việc hôm qua: động từ ở quá khứ. Động từ thường thêm -ed (fixed); động từ bất quy tắc thì đổi dạng (find → found, write → wrote, go → went).', 'Yesterday I ___.',
    ['fixed the build', 'Hôm qua tôi đã sửa xong bản build.'], ['found the bug', 'Hôm qua tôi đã tìm ra lỗi.'], ['wrote the test plan', 'Hôm qua tôi đã viết kế hoạch kiểm thử.'], ['met the customer', 'Hôm qua tôi đã gặp khách hàng.'], ['went to the lab', 'Hôm qua tôi đã đến phòng thí nghiệm.']),
  // 14, level 2
  g('is used to + verb', 'Giải thích công dụng: It is used to + động từ nguyên mẫu = được dùng để.', 'It is used to ___.',
    ['measure the temperature', 'Nó được dùng để đo nhiệt độ.'], ['store data when the power is off', 'Nó được dùng để lưu dữ liệu khi mất điện.'], ['check if a message is correct', 'Nó được dùng để kiểm tra một bản tin có đúng không.'], ['wake up the controller', 'Nó được dùng để đánh thức bộ điều khiển.'], ['share the bus fairly', 'Nó được dùng để chia sẻ đường bus một cách công bằng.']),
  // 15, level 1
  g('How was your …?', 'Hỏi thăm một chuyện đã qua: How was your + danh từ? Trả lời: It was great, thanks.', 'How was your ___?',
    ['day', 'Một ngày của bạn thế nào?'], ['trip', 'Chuyến đi của bạn thế nào?'], ['holiday', 'Kỳ nghỉ của bạn thế nào?'], ['first week', 'Tuần đầu tiên của bạn thế nào?'], ['lunch', 'Bữa trưa của bạn thế nào?']),
  // 16, level 2
  g('I suggest that we …', 'Đề xuất: I suggest that we + động từ nguyên mẫu (không thêm to, không thêm s).', 'I suggest that we ___.',
    ['move the deadline', 'Tôi đề xuất chúng ta dời hạn chót.'], ['test it on the car', 'Tôi đề xuất chúng ta thử nó trên xe.'], ['split the task', 'Tôi đề xuất chúng ta chia nhỏ công việc.'], ['ask the hardware team', 'Tôi đề xuất chúng ta hỏi nhóm phần cứng.'], ['add more logging', 'Tôi đề xuất chúng ta ghi log nhiều hơn.']),
  // 17, level 2
  g('I see your point, but …', 'Không đồng ý một cách lịch sự: công nhận ý người kia trước, rồi but + lý do của mình.', 'I see your point, but ___.',
    ['I am not sure it works', 'Tôi hiểu ý bạn, nhưng tôi không chắc cách đó hiệu quả.'], ['it adds risk', 'Tôi hiểu ý bạn, nhưng cách đó làm tăng rủi ro.'], ['we do not have time', 'Tôi hiểu ý bạn, nhưng chúng ta không có thời gian.'], ['the customer wants it now', 'Tôi hiểu ý bạn, nhưng khách hàng muốn có nó ngay.'], ['it needs more memory', 'Tôi hiểu ý bạn, nhưng cách đó cần nhiều bộ nhớ hơn.']),
  // 18, level 1
  g('I am writing to …', 'Mở đầu email: I am writing to + động từ nguyên mẫu, để nói ngay mục đích của email.', 'I am writing to ___.',
    ['ask for your help', 'Tôi viết email này để nhờ bạn giúp đỡ.'], ['ask about the delivery date', 'Tôi viết email này để hỏi về ngày giao hàng.'], ['confirm the meeting', 'Tôi viết email này để xác nhận cuộc họp.'], ['share the test results', 'Tôi viết email này để chia sẻ kết quả kiểm thử.'], ['follow up on my last email', 'Tôi viết email này để hỏi tiếp về email trước của tôi.']),
  // 19, level 2
  g('as soon as possible', 'Hứa với khách hàng: We will + động từ + as soon as possible = sớm nhất có thể.', 'We will ___ as soon as possible.',
    ['look into it', 'Chúng tôi sẽ xem xét việc này sớm nhất có thể.'], ['send you the fix', 'Chúng tôi sẽ gửi bản sửa cho bạn sớm nhất có thể.'], ['check the logs', 'Chúng tôi sẽ kiểm tra log sớm nhất có thể.'], ['call you back', 'Chúng tôi sẽ gọi lại cho bạn sớm nhất có thể.'], ['update the software', 'Chúng tôi sẽ cập nhật phần mềm sớm nhất có thể.']),
  // 20, level 2
  g('responsible for + -ing', 'Nói nhiệm vụ của một khối: is responsible for + động từ thêm -ing = chịu trách nhiệm.', 'This part is responsible for ___.',
    ['controlling the motor', 'Phần này chịu trách nhiệm điều khiển động cơ.'], ['reading the sensors', 'Phần này chịu trách nhiệm đọc các cảm biến.'], ['sending the messages', 'Phần này chịu trách nhiệm gửi các bản tin.'], ['saving the settings', 'Phần này chịu trách nhiệm lưu các cài đặt.'], ['handling errors', 'Phần này chịu trách nhiệm xử lý lỗi.']),
  // 21, level 2
  g('If + present, present', 'Điều luôn xảy ra: If + hiện tại đơn, hiện tại đơn. Dùng để mô tả hệ thống phản ứng thế nào.', 'If the sensor fails, the system ___.',
    ['switches off', 'Nếu cảm biến hỏng, hệ thống sẽ tắt.'], ['goes to a safe state', 'Nếu cảm biến hỏng, hệ thống chuyển sang trạng thái an toàn.'], ['stops the motor', 'Nếu cảm biến hỏng, hệ thống dừng động cơ.'], ['sets an error code', 'Nếu cảm biến hỏng, hệ thống ghi một mã lỗi.'], ['warns the driver', 'Nếu cảm biến hỏng, hệ thống cảnh báo người lái.']),
  // 22, level 1
  g('plan to + verb', 'Nói kế hoạch: We plan to + động từ nguyên mẫu. this week = tuần này.', 'We plan to ___ this week.',
    ['finish the driver', 'Tuần này chúng tôi dự định làm xong driver.'], ['test on the car', 'Tuần này chúng tôi dự định thử trên xe.'], ['review the design', 'Tuần này chúng tôi dự định xem lại thiết kế.'], ['release version two', 'Tuần này chúng tôi dự định phát hành phiên bản hai.'], ['clean up the old code', 'Tuần này chúng tôi dự định dọn dẹp code cũ.']),
  // 23, level 2
  g('has been + past participle', 'Bị động ở hiện tại hoàn thành: has been + dạng thứ ba = đã bị (và vẫn còn ảnh hưởng tới bây giờ).', 'The delivery has been delayed ___.',
    ['by one week', 'Việc giao hàng đã bị chậm một tuần.'], ['by two weeks', 'Việc giao hàng đã bị chậm hai tuần.'], ['until next month', 'Việc giao hàng đã bị hoãn đến tháng sau.'], ['because of a strike', 'Việc giao hàng đã bị chậm vì một cuộc đình công.'], ['again', 'Việc giao hàng lại bị chậm.']),
  // 24, level 1
  g('First, …', 'Hướng dẫn từng bước: First, + động từ nguyên mẫu. Sau đó dùng Then, After that, Finally.', 'First, ___.',
    ['log in to the server', 'Đầu tiên, đăng nhập vào máy chủ.'], ['open the project', 'Đầu tiên, mở dự án.'], ['connect the debugger', 'Đầu tiên, kết nối bộ gỡ lỗi.'], ['build the code', 'Đầu tiên, build code.'], ['flash the board', 'Đầu tiên, nạp chương trình vào bo mạch.']),
  // 25, level 2
  g('not as … as', 'So sánh kém: not as + tính từ + as = không bằng. Option B is not as fast as option A = B chậm hơn A.', 'Option B is not as ___ as option A.',
    ['expensive', 'Phương án B không đắt bằng phương án A.'], ['fast', 'Phương án B không nhanh bằng phương án A.'], ['easy to test', 'Phương án B không dễ kiểm thử bằng phương án A.'], ['reliable', 'Phương án B không đáng tin cậy bằng phương án A.'], ['well known', 'Phương án B không được biết đến nhiều bằng phương án A.']),
  // 26, level 2
  g('went up, fell, stayed', 'Mô tả xu hướng ở quá khứ: go up → went up (tăng), fall → fell (giảm), stay → stayed (giữ nguyên), double → doubled (tăng gấp đôi).', 'The error rate ___ last month.',
    ['dropped by half', 'Tháng trước tỉ lệ lỗi giảm một nửa.'], ['went up slightly', 'Tháng trước tỉ lệ lỗi tăng nhẹ.'], ['fell sharply', 'Tháng trước tỉ lệ lỗi giảm mạnh.'], ['stayed the same', 'Tháng trước tỉ lệ lỗi giữ nguyên.'], ['doubled', 'Tháng trước tỉ lệ lỗi tăng gấp đôi.']),
  // 27, level 2
  g('I have + past participle', 'Kinh nghiệm đến bây giờ: I have + dạng thứ ba (worked). for + khoảng thời gian: for five years.', 'I have worked ___.',
    ['as an embedded developer for five years', 'Tôi đã làm lập trình viên nhúng được năm năm.'], ['with AUTOSAR for three years', 'Tôi đã làm việc với AUTOSAR được ba năm.'], ['on safety projects', 'Tôi đã làm các dự án về an toàn.'], ['in two different teams', 'Tôi đã làm ở hai nhóm khác nhau.'], ['with customers in Japan', 'Tôi đã làm việc với khách hàng ở Nhật Bản.']),
  // 28, level 2
  g('One of my … is that …', 'Nói về điểm yếu: One of my weaknesses is that + một câu đầy đủ. one of my + danh từ số nhiều.', 'One of my weaknesses is that ___.',
    ['I spend too long on details', 'Một trong những điểm yếu của tôi là tôi mất quá nhiều thời gian vào chi tiết.'], ['I talk too fast', 'Một trong những điểm yếu của tôi là tôi nói quá nhanh.'], ['I find it hard to say no', 'Một trong những điểm yếu của tôi là tôi khó nói không.'], ['I want everything perfect', 'Một trong những điểm yếu của tôi là tôi muốn mọi thứ hoàn hảo.'], ['I ask for help too late', 'Một trong những điểm yếu của tôi là tôi nhờ giúp đỡ quá muộn.']),
  // 29, level 1
  g('I would like to learn how to …', 'Nói điều muốn học: I would like to = tôi muốn (lịch sự). how to + động từ = cách làm gì.', 'I would like to learn how to ___.',
    ['use the debugger', 'Tôi muốn học cách dùng bộ gỡ lỗi.'], ['use the oscilloscope', 'Tôi muốn học cách dùng máy hiện sóng.'], ['write better tests', 'Tôi muốn học cách viết bài kiểm thử tốt hơn.'], ['read a datasheet', 'Tôi muốn học cách đọc datasheet.'], ['give a talk', 'Tôi muốn học cách thuyết trình.']),
  // 30, level 1
  g('Next time we will …', 'Rút kinh nghiệm: Next time we will + động từ nguyên mẫu = lần sau chúng ta sẽ.', 'Next time we will ___.',
    ['start earlier', 'Lần sau chúng ta sẽ bắt đầu sớm hơn.'], ['test earlier', 'Lần sau chúng ta sẽ kiểm thử sớm hơn.'], ['plan more time', 'Lần sau chúng ta sẽ dự trù nhiều thời gian hơn.'], ['ask the customer sooner', 'Lần sau chúng ta sẽ hỏi khách hàng sớm hơn.'], ['write it down', 'Lần sau chúng ta sẽ ghi lại.']),
  // 31, level 2
  g('the message that …', 'Mệnh đề quan hệ: that + động từ, để nói rõ đang nói tới thứ nào. This is the message that carries the speed.', 'This is the message that ___.',
    ['controls the lights', 'Đây là bản tin điều khiển đèn.'], ['carries the speed', 'Đây là bản tin mang tốc độ xe.'], ['wakes up the network', 'Đây là bản tin đánh thức mạng.'], ['reports errors', 'Đây là bản tin báo lỗi.'], ['sends the door status', 'Đây là bản tin gửi trạng thái cửa.']),
  // 32, level 2
  g('According to …', 'Dẫn nguồn: According to the datasheet, + câu = theo datasheet thì.', 'According to the datasheet, ___.',
    ['the input is not protected', 'Theo datasheet, chân vào này không được bảo vệ.'], ['the chip runs at three volts', 'Theo datasheet, con chip chạy ở ba vôn.'], ['this pin needs a pull-up', 'Theo datasheet, chân này cần điện trở kéo lên.'], ['the timer has four channels', 'Theo datasheet, bộ định thời có bốn kênh.'], ['we need a short delay here', 'Theo datasheet, ở đây cần một khoảng trễ ngắn.']),
  // 33, level 2
  g('is + past participle (passive)', 'Bị động ở hiện tại: is + dạng thứ ba (read, checked, sent). by + ai hoặc cái gì làm việc đó.', 'The data is ___ by the lower layer.',
    ['collected', 'Dữ liệu được tầng dưới thu thập.'], ['read', 'Dữ liệu được tầng dưới đọc.'], ['checked', 'Dữ liệu được tầng dưới kiểm tra.'], ['packed into a frame', 'Dữ liệu được tầng dưới đóng vào một khung.'], ['sent', 'Dữ liệu được tầng dưới gửi đi.']),
  // 34, level 2
  g('run out of', 'run out of + danh từ = hết, cạn. Đang dần hết: We are running out of …', 'We are running out of ___.',
    ['stack', 'Chúng ta sắp hết bộ nhớ ngăn xếp.'], ['RAM', 'Chúng ta sắp hết RAM.'], ['flash', 'Chúng ta sắp hết bộ nhớ flash.'], ['time', 'Chúng ta sắp hết thời gian.'], ['space on the server', 'Chúng ta sắp hết dung lượng trên máy chủ.']),
  // 35, level 2
  g('Have you … yet?', 'Hỏi việc đã làm xong chưa: Have you + dạng thứ ba + yet? yet đứng cuối câu hỏi = chưa.', 'Have you ___ yet?',
    ['pulled the latest changes', 'Bạn đã lấy các thay đổi mới nhất chưa?'], ['merged your branch', 'Bạn đã merge nhánh của bạn chưa?'], ['pushed the fix', 'Bạn đã đẩy bản sửa lên chưa?'], ['resolved the conflicts', 'Bạn đã giải quyết các xung đột chưa?'], ['tagged the commit', 'Bạn đã gắn tag cho commit chưa?']),
  // 36, level 2
  g('need to + verb', 'Nói việc cần làm: need to + động từ nguyên mẫu. Before we release = trước khi phát hành.', 'Before we release, we need to ___.',
    ['fix the last bug', 'Trước khi phát hành, chúng ta cần sửa lỗi cuối cùng.'], ['run the full test', 'Trước khi phát hành, chúng ta cần chạy toàn bộ kiểm thử.'], ['update the release notes', 'Trước khi phát hành, chúng ta cần cập nhật ghi chú phát hành.'], ['tag the version', 'Trước khi phát hành, chúng ta cần gắn tag cho phiên bản.'], ['get approval', 'Trước khi phát hành, chúng ta cần được phê duyệt.']),
  // 37, level 1
  g('Could I take … off?', 'Xin nghỉ: Could I take + ngày + off? = Tôi xin nghỉ … được không?', 'Could I take ___ off?',
    ['tomorrow', 'Tôi xin nghỉ ngày mai được không?'], ['Friday', 'Tôi xin nghỉ thứ Sáu được không?'], ['next Monday', 'Tôi xin nghỉ thứ Hai tuần sau được không?'], ['two days', 'Tôi xin nghỉ hai ngày được không?'], ['the afternoon', 'Tôi xin nghỉ buổi chiều được không?']),
  // 38, level 1
  g('Be careful with …', 'Nhắc cẩn thận: Be careful with + danh từ. Câu mệnh lệnh bắt đầu bằng động từ.', 'Be careful with ___.',
    ['the probe', 'Cẩn thận với que đo.'], ['the power supply', 'Cẩn thận với bộ nguồn.'], ['the hot iron', 'Cẩn thận với mỏ hàn nóng.'], ['that cable', 'Cẩn thận với sợi cáp đó.'], ['the high voltage', 'Cẩn thận với điện áp cao.']),
  // 39, level 1
  g('I am afraid I cannot …', 'Từ chối nhẹ nhàng: I am afraid = tôi e là. cannot + động từ nguyên mẫu.', 'I am afraid I cannot ___.',
    ['come on Friday', 'Tôi e là tôi không đến được vào thứ Sáu.'], ['join the meeting', 'Tôi e là tôi không tham gia cuộc họp được.'], ['finish it today', 'Tôi e là tôi không làm xong trong hôm nay được.'], ['take on more work', 'Tôi e là tôi không nhận thêm việc được.'], ['help this week', 'Tôi e là tuần này tôi không giúp được.']),
  // 40, level 2
  g('It would be better if you …', 'Góp ý nhẹ nhàng: It would be better if you + động từ ở quá khứ (wrote, added). Quá khứ ở đây không chỉ thời gian, chỉ làm câu mềm hơn.', 'It would be better if you ___.',
    ['split this change', 'Sẽ tốt hơn nếu bạn chia nhỏ thay đổi này.'], ['wrote shorter functions', 'Sẽ tốt hơn nếu bạn viết các hàm ngắn hơn.'], ['added a few comments', 'Sẽ tốt hơn nếu bạn thêm vài chú thích.'], ['tested the edge cases', 'Sẽ tốt hơn nếu bạn kiểm thử các trường hợp biên.'], ['asked earlier', 'Sẽ tốt hơn nếu bạn hỏi sớm hơn.']),
  // 41, level 1
  g('How long does it take to …?', 'Hỏi mất bao lâu: How long does it take to + động từ nguyên mẫu?', 'How long does it take to ___?',
    ['get to the office', 'Đi đến văn phòng mất bao lâu?'], ['get to the station', 'Đi đến nhà ga mất bao lâu?'], ['get to the plant', 'Đi đến nhà máy mất bao lâu?'], ['go through security', 'Qua cửa an ninh mất bao lâu?'], ['get there by train', 'Đi tàu đến đó mất bao lâu?']),
  // 42, level 1
  g('What about …?', 'Gợi ý: What about + danh từ, hoặc + động từ thêm -ing? = còn … thì sao?', 'What about ___?',
    ['pizza', 'Ăn pizza thì sao?'], ['the Thai place', 'Quán Thái thì sao?'], ['some noodles', 'Ăn mì thì sao?'], ['eating outside', 'Ăn ở ngoài trời thì sao?'], ['the new canteen', 'Căng tin mới thì sao?']),
  // 43, level 2
  g('I would like to … next year', 'Nói mục tiêu một cách lịch sự: I would like to + động từ nguyên mẫu. next year = năm sau.', 'Next year I would like to ___.',
    ['take on more responsibility', 'Năm sau tôi muốn nhận thêm trách nhiệm.'], ['lead a small team', 'Năm sau tôi muốn dẫn dắt một nhóm nhỏ.'], ['get a certificate', 'Năm sau tôi muốn lấy một chứng chỉ.'], ['work more with customers', 'Năm sau tôi muốn làm việc nhiều hơn với khách hàng.'], ['learn functional safety', 'Năm sau tôi muốn học về an toàn chức năng.']),
  // 44, level 1
  g('It is + time', 'Nói giờ ở nơi khác: It is + giờ hoặc buổi + in + nơi chốn + now.', 'It is ___ in Germany now.',
    ['nine in the morning', 'Ở Đức bây giờ là chín giờ sáng.'], ['early morning', 'Ở Đức bây giờ là sáng sớm.'], ['late at night', 'Ở Đức bây giờ là đêm khuya.'], ['lunchtime', 'Ở Đức bây giờ là giờ ăn trưa.'], ['the end of the day', 'Ở Đức bây giờ là cuối ngày.']),
  // 45, level 1
  g('Thanks to …', 'Cảm ơn và ghi nhận: Thanks to + người hoặc điều gì = nhờ có. we made it = chúng ta đã làm được.', 'Thanks to ___, we made it.',
    ['all of you', 'Nhờ có tất cả các bạn, chúng ta đã làm được.'], ['your hard work', 'Nhờ sự chăm chỉ của các bạn, chúng ta đã làm được.'], ['the test team', 'Nhờ có nhóm kiểm thử, chúng ta đã làm được.'], ['good planning', 'Nhờ lập kế hoạch tốt, chúng ta đã làm được.'], ['everyone in this room', 'Nhờ có mọi người trong phòng này, chúng ta đã làm được.']),
  // 46, level 3
  g('Even though …', 'Nhượng bộ: Even though + một câu = mặc dù. Dùng để thừa nhận điểm yếu rồi vẫn giữ lựa chọn.', 'Even though ___, I prefer option A.',
    ['it takes longer', 'Mặc dù mất nhiều thời gian hơn, tôi vẫn chọn phương án A.'], ['it is slower', 'Mặc dù chậm hơn, tôi vẫn chọn phương án A.'], ['it costs more', 'Mặc dù tốn kém hơn, tôi vẫn chọn phương án A.'], ['it needs more memory', 'Mặc dù cần nhiều bộ nhớ hơn, tôi vẫn chọn phương án A.'], ['nobody here has used it', 'Mặc dù ở đây chưa ai dùng nó, tôi vẫn chọn phương án A.']),
  // 47, level 3
  g('as long as', 'Đặt điều kiện khi thương lượng: as long as + câu ở hiện tại = miễn là.', 'We can do it by Friday, as long as ___.',
    ['the scope stays the same', 'Chúng tôi có thể xong trước thứ Sáu, miễn là phạm vi giữ nguyên.'], ['we drop the extra feature', 'Chúng tôi có thể xong trước thứ Sáu, miễn là bỏ tính năng thêm.'], ['the hardware arrives on time', 'Chúng tôi có thể xong trước thứ Sáu, miễn là phần cứng đến đúng hạn.'], ['nobody changes the requirements', 'Chúng tôi có thể xong trước thứ Sáu, miễn là không ai đổi yêu cầu.'], ['we get one more tester', 'Chúng tôi có thể xong trước thứ Sáu, miễn là có thêm một người kiểm thử.']),
  // 48, level 3
  g('I understand that …', 'Thể hiện sự thấu hiểu trước khi trả lời: I understand that + một câu đầy đủ.', 'I understand that ___, and we are on it.',
    ['you are frustrated', 'Tôi hiểu là bạn đang bực mình, và chúng tôi đang xử lý.'], ['this is urgent for you', 'Tôi hiểu là việc này gấp với bạn, và chúng tôi đang xử lý.'], ['the delay hurts your plan', 'Tôi hiểu là sự chậm trễ ảnh hưởng đến kế hoạch của bạn, và chúng tôi đang xử lý.'], ['you expected more', 'Tôi hiểu là bạn đã mong đợi nhiều hơn, và chúng tôi đang xử lý.'], ['it has happened before', 'Tôi hiểu là chuyện này đã từng xảy ra, và chúng tôi đang xử lý.']),
  // 49, level 3
  g('happened because + past', 'Giải thích nguyên nhân gốc: happened because + một câu ở quá khứ (was, wrote, overflowed).', 'The crash happened because ___.',
    ['the buffer overflowed', 'Lỗi treo xảy ra vì bộ đệm bị tràn.'], ['the stack was too small', 'Lỗi treo xảy ra vì ngăn xếp quá nhỏ.'], ['two tasks wrote the same variable', 'Lỗi treo xảy ra vì hai tác vụ cùng ghi vào một biến.'], ['the watchdog was not fed', 'Lỗi treo xảy ra vì watchdog không được làm mới.'], ['a pointer was never checked', 'Lỗi treo xảy ra vì một con trỏ không bao giờ được kiểm tra.']),
  // 50, level 3
  g('If I were you, I would …', 'Khuyên: If I were you, I would + động từ nguyên mẫu = nếu tôi là bạn thì tôi sẽ. Luôn dùng were, kể cả với I.', 'If I were you, I would ___.',
    ['start with the datasheet', 'Nếu tôi là bạn, tôi sẽ bắt đầu từ datasheet.'], ['ask for a review early', 'Nếu tôi là bạn, tôi sẽ nhờ review sớm.'], ['write the test first', 'Nếu tôi là bạn, tôi sẽ viết bài kiểm thử trước.'], ['read the old code', 'Nếu tôi là bạn, tôi sẽ đọc code cũ.'], ['take a short break', 'Nếu tôi là bạn, tôi sẽ nghỉ một chút.']),
  // 51, level 3
  g('start by + -ing', 'Mở đầu cuộc họp: I would like to start by + động từ thêm -ing = tôi muốn bắt đầu bằng việc.', 'I would like to start by ___.',
    ['going through the agenda', 'Tôi muốn bắt đầu bằng việc điểm qua chương trình họp.'], ['looking at the open issues', 'Tôi muốn bắt đầu bằng việc xem các vấn đề còn mở.'], ['thanking the test team', 'Tôi muốn bắt đầu bằng việc cảm ơn nhóm kiểm thử.'], ['reviewing last week', 'Tôi muốn bắt đầu bằng việc nhìn lại tuần trước.'], ['agreeing on the goal', 'Tôi muốn bắt đầu bằng việc thống nhất mục tiêu.']),
  // 52, level 3
  g('The main benefit is that …', 'Nêu lợi ích chính với cấp trên: The main benefit is that + một câu đầy đủ.', 'The main benefit is that ___.',
    ['it lowers the cost', 'Lợi ích chính là nó giảm chi phí.'], ['we save two months', 'Lợi ích chính là chúng ta tiết kiệm được hai tháng.'], ['we need fewer parts', 'Lợi ích chính là chúng ta cần ít linh kiện hơn.'], ['the customer gets it sooner', 'Lợi ích chính là khách hàng nhận được sớm hơn.'], ['testing becomes easier', 'Lợi ích chính là việc kiểm thử trở nên dễ hơn.']),
  // 53, level 3
  g('Are you sure we can …?', 'Nghi ngờ một ước lượng một cách lịch sự: Are you sure we can + động từ nguyên mẫu?', 'Are you sure we can ___ in two weeks?',
    ['do all of this', 'Bạn có chắc chúng ta làm hết những việc này trong hai tuần không?'], ['test everything', 'Bạn có chắc chúng ta kiểm thử hết mọi thứ trong hai tuần không?'], ['finish the integration', 'Bạn có chắc chúng ta tích hợp xong trong hai tuần không?'], ['fix all the open bugs', 'Bạn có chắc chúng ta sửa hết các lỗi còn mở trong hai tuần không?'], ['get the new hardware', 'Bạn có chắc chúng ta có phần cứng mới trong hai tuần không?']),
  // 54, level 3
  g('It seems to me that …', 'Nói ý kiến nhẹ nhàng, không đổ lỗi: It seems to me that + một câu = theo tôi thấy thì.', 'It seems to me that ___.',
    ['we want the same thing', 'Theo tôi thấy thì chúng ta đều muốn cùng một điều.'], ['we are not listening to each other', 'Theo tôi thấy thì chúng ta chưa lắng nghe nhau.'], ['the tasks are not clear', 'Theo tôi thấy thì các công việc chưa rõ ràng.'], ['some people have too much work', 'Theo tôi thấy thì một số người đang có quá nhiều việc.'], ['we need to talk more often', 'Theo tôi thấy thì chúng ta cần trao đổi thường xuyên hơn.']),
  // 55, level 3
  g('If + present, will', 'Điều kiện có thể xảy ra (loại 1): If + hiện tại đơn, will + động từ nguyên mẫu. Không dùng will sau if.', 'If the supplier is late, we will ___.',
    ['have a problem', 'Nếu nhà cung cấp giao muộn, chúng ta sẽ gặp vấn đề.'], ['miss the deadline', 'Nếu nhà cung cấp giao muộn, chúng ta sẽ trễ hạn.'], ['need another plan', 'Nếu nhà cung cấp giao muộn, chúng ta sẽ cần một kế hoạch khác.'], ['have to tell the customer', 'Nếu nhà cung cấp giao muộn, chúng ta sẽ phải báo cho khách hàng.'], ['lose two weeks', 'Nếu nhà cung cấp giao muộn, chúng ta sẽ mất hai tuần.']),
  // 56, level 3
  g('The first thing we need to do is …', 'Ưu tiên trong lúc khẩn cấp: The first thing we need to do is + động từ nguyên mẫu = việc đầu tiên cần làm là.', 'The first thing we need to do is ___.',
    ['inform the team', 'Việc đầu tiên chúng ta cần làm là báo cho cả nhóm.'], ['stop the release', 'Việc đầu tiên chúng ta cần làm là dừng việc phát hành.'], ['call the customer', 'Việc đầu tiên chúng ta cần làm là gọi cho khách hàng.'], ['find the root cause', 'Việc đầu tiên chúng ta cần làm là tìm nguyên nhân gốc.'], ['roll back the update', 'Việc đầu tiên chúng ta cần làm là quay lại bản trước khi cập nhật.']),
  // 57, level 3
  g('If + past, would', 'Điều kiện không có thật lúc này (loại 2): If + quá khứ (had), would + động từ nguyên mẫu.', 'If I had more time, I would ___.',
    ['improve the test setup', 'Nếu có thêm thời gian, tôi sẽ cải thiện hệ thống kiểm thử.'], ['automate the tests', 'Nếu có thêm thời gian, tôi sẽ tự động hóa các bài kiểm thử.'], ['write more documentation', 'Nếu có thêm thời gian, tôi sẽ viết thêm tài liệu.'], ['study functional safety', 'Nếu có thêm thời gian, tôi sẽ học về an toàn chức năng.'], ['help more junior engineers', 'Nếu có thêm thời gian, tôi sẽ giúp thêm các kỹ sư mới.']),
  // 58, level 3
  g('was + -ing when + past', 'Kể chuyện: một việc đang diễn ra (was + -ing) thì một việc khác xen vào (quá khứ đơn).', 'I was ___ when the phone rang.',
    ['flashing the board', 'Tôi đang nạp chương trình vào bo mạch thì điện thoại reo.'], ['driving home', 'Tôi đang lái xe về nhà thì điện thoại reo.'], ['testing the brakes', 'Tôi đang thử phanh thì điện thoại reo.'], ['having lunch', 'Tôi đang ăn trưa thì điện thoại reo.'], ['about to leave', 'Tôi vừa định về thì điện thoại reo.']),
  // 59, level 3
  g('More and more …', 'Nói về xu hướng: More and more + danh từ số nhiều + động từ = ngày càng nhiều.', 'More and more ___.',
    ['cars are becoming electric', 'Ngày càng nhiều xe chuyển sang chạy điện.'], ['cars are connected to the cloud', 'Ngày càng nhiều xe được kết nối với đám mây.'], ['functions run on one central computer', 'Ngày càng nhiều chức năng chạy trên một máy tính trung tâm.'], ['updates are sent over the air', 'Ngày càng nhiều bản cập nhật được gửi qua mạng không dây.'], ['engineers work remotely', 'Ngày càng nhiều kỹ sư làm việc từ xa.']),
  // 60, level 3
  g('will have + past participle', 'Tương lai hoàn thành: By + thời điểm, I will have + dạng thứ ba = đến lúc đó tôi sẽ làm xong rồi.', 'By the end of next year, I will have ___.',
    ['moved into a lead role', 'Đến cuối năm sau, tôi sẽ lên vị trí trưởng nhóm.'], ['led a full project', 'Đến cuối năm sau, tôi sẽ dẫn dắt xong một dự án trọn vẹn.'], ['passed the certificate', 'Đến cuối năm sau, tôi sẽ thi đỗ chứng chỉ rồi.'], ['built my own test tool', 'Đến cuối năm sau, tôi sẽ tự làm xong một công cụ kiểm thử.'], ['become more fluent in English', 'Đến cuối năm sau, tôi sẽ nói tiếng Anh trôi chảy hơn.']),
];
